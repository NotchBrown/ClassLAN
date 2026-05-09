#include "server/class_server.h"
#include "service/student_mgmt_service.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDateTime>
#include <QUuid>
#include <QRegularExpression>
#include <QDebug>

ClassServer::ClassServer(QObject *parent) : QObject(parent) {
  connect(&m_server, &QTcpServer::newConnection, this, &ClassServer::onNewConnection);
  connect(&m_heartbeatTimer, &QTimer::timeout, this, &ClassServer::onHeartbeatTimer);
}

ClassServer::~ClassServer() {
  stopServer();
}

bool ClassServer::startServer(int port, const QString &password, const QString &groupName) {
  if (m_state != ServerState::SS0_STOPPED) {
    return false;
  }

  m_password = password;
  m_groupName = groupName;
  m_state = ServerState::SS1_STARTING;
  emit stateChanged(m_state);

  if (!m_server.listen(QHostAddress::Any, port)) {
    qWarning() << "Failed to listen on port" << port << ":" << m_server.errorString();
    m_state = ServerState::SS5_ERROR;
    emit stateChanged(m_state);
    return false;
  }

  m_state = ServerState::SS2_WAITING;
  emit stateChanged(m_state);
  m_heartbeatTimer.start(kHeartbeatInterval);

  TEACHER_DEBUG << "Server started on port" << port << "for group" << groupName;
  return true;
}

void ClassServer::stopServer() {
  m_heartbeatTimer.stop();
  
  for (auto &client : m_clients) {
    if (client.socket) {
      sendResponse(client.socket, "DISCONNECT", {{"reason", "Server stopped"}});
      client.socket->close();
      client.socket->deleteLater();
    }
  }
  m_clients.clear();
  m_sessionTokens.clear();
  m_readBuffers.clear();
  
  m_server.close();
  m_state = ServerState::SS0_STOPPED;
  emit stateChanged(m_state);
  TEACHER_DEBUG << "Server stopped";
}

ClassServer::ServerState ClassServer::getState() const {
  return m_state;
}

QString ClassServer::getStateString() const {
  switch (m_state) {
    case ServerState::SS0_STOPPED: return "Stopped";
    case ServerState::SS1_STARTING: return "Starting";
    case ServerState::SS2_WAITING: return "Waiting for connections";
    case ServerState::SS3_AUTHENTICATING: return "Authenticating";
    case ServerState::SS4_CONNECTED: return "Connected";
    case ServerState::SS5_ERROR: return "Error";
    default: return "Unknown";
  }
}

void ClassServer::onNewConnection() {
  QTcpSocket *socket = m_server.nextPendingConnection();
  if (!socket) return;

  connect(socket, &QTcpSocket::readyRead, this, &ClassServer::onReadyRead);
  connect(socket, &QTcpSocket::disconnected, this, &ClassServer::onDisconnected);

  ClientInfo info;
  info.socket = socket;
  info.authenticated = false;
  info.signedIn = false;
  info.lastHeartbeat = QDateTime::currentMSecsSinceEpoch();
  m_clients[socket] = info;
  
  m_readBuffers[socket].clear();
  TEACHER_DEBUG << "New client connected";
}

void ClassServer::onReadyRead() {
  QTcpSocket *socket = qobject_cast<QTcpSocket*>(sender());
  if (!socket || !m_clients.contains(socket)) {
    return;
  }

  m_readBuffers[socket].append(socket->readAll());

  QByteArray &buffer = m_readBuffers[socket];
  while (true) {
    int newlineIndex = buffer.indexOf('\n');
    if (newlineIndex < 0) {
      break;
    }

    QByteArray frame = buffer.left(newlineIndex).trimmed();
    buffer.remove(0, newlineIndex + 1);

    if (!frame.isEmpty()) {
      processMessage(socket, frame);
    }
  }
}

void ClassServer::onDisconnected() {
  QTcpSocket *socket = qobject_cast<QTcpSocket*>(sender());
  if (!socket || !m_clients.contains(socket)) {
    return;
  }

  ClientInfo info = m_clients[socket];
  QString clientId = info.clientId;
  
  if (info.signedIn) {
    emit clientDisconnected(clientId);
  }
  
  if (!info.sessionToken.isEmpty()) {
    m_sessionTokens.remove(info.sessionToken);
  }
  
  m_clients.remove(socket);
  m_readBuffers.remove(socket);
  socket->deleteLater();
  TEACHER_DEBUG << "Client disconnected";
}

void ClassServer::onHeartbeatTimer() {
  qint64 now = QDateTime::currentMSecsSinceEpoch();
  
  QList<QTcpSocket*> toRemove;
  
  for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
    ClientInfo &info = it.value();
    
    if (!info.authenticated && !info.signedIn) {
      if (now - info.lastHeartbeat > 10000) {
        toRemove.append(it.key());
      }
      continue;
    }
    
    if (now - info.lastHeartbeat > kHeartbeatTimeout) {
      emit heartbeatTimeout(info.clientId);
      toRemove.append(it.key());
    }
  }
  
  for (QTcpSocket *socket : toRemove) {
    if (m_clients.contains(socket)) {
      if (!m_clients[socket].sessionToken.isEmpty()) {
        m_sessionTokens.remove(m_clients[socket].sessionToken);
      }
      m_clients[socket].socket->close();
      m_clients.remove(socket);
      m_readBuffers.remove(socket);
    }
  }
}

void ClassServer::processMessage(QTcpSocket *socket, const QByteArray &data) {
  if (!m_clients.contains(socket)) {
    return;
  }

  QJsonParseError parseError;
  QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
  
  if (parseError.error != QJsonParseError::NoError) {
    qWarning() << "Invalid JSON:" << parseError.errorString();
    sendResponse(socket, "ERROR", {{"reason", "Invalid JSON"}});
    return;
  }

  if (!doc.isObject()) {
    sendResponse(socket, "ERROR", {{"reason", "Invalid format"}});
    return;
  }

  QJsonObject obj = doc.object();
  QString type = obj["type"].toString();
  QJsonObject dataObj = obj["data"].toObject();
  
  TEACHER_DEBUG << "Received message type:" << type;
  
  if (type == "AUTH_REQUEST") {
    handleAuthRequest(socket, dataObj);
  } else if (type == "SIGN_IN_REQUEST") {
    handleSignInRequest(socket, dataObj);
  } else if (type == "HEARTBEAT") {
    ClientInfo &info = m_clients[socket];
    info.lastHeartbeat = QDateTime::currentMSecsSinceEpoch();
    // Check handRaised flag in heartbeat payload
    bool handRaised = dataObj["handRaised"].toBool(false);
    // If student is ignored, do not change their hand state
    if (!info.ignored && !m_ignoredStudentIds.contains(info.studentId)) {
      if (handRaised != info.handRaised) {
        info.handRaised = handRaised;
        // Emit change so UI can respond if needed
        if (info.signedIn && !info.clientId.isEmpty()) {
          emit studentHandStateChanged(info.clientId, info.handRaised);
        }
      }
    } else {
      TEACHER_DEBUG << "Ignoring heartbeat hand state from" << info.clientId;
    }
    sendResponse(socket, "HEARTBEAT", {});
  } else if (type == "CHAT") {
    ClientInfo &info = m_clients[socket];
    if (!info.signedIn) {
      sendResponse(socket, "ERROR", {{"reason", "Not signed in"}});
      return;
    }
    // Drop chat messages silently from ignored students
    if (info.ignored || m_ignoredStudentIds.contains(info.studentId)) {
      TEACHER_DEBUG << "Dropping CHAT from ignored student" << info.clientId;
      return;
    }
    if (!m_allowPublicChat) {
      sendResponse(socket, "ERROR", {{"reason", "Public chat disabled"}});
      return;
    }
    QString msg = dataObj["message"].toString();
    QString from = info.clientId.isEmpty() ? (info.studentId + ":" + info.studentName) : info.clientId;
    broadcastChat(from, msg);
  } else if (type == "DISCONNECT") {
    ClientInfo info = m_clients[socket];
    if (info.signedIn) {
      emit clientDisconnected(info.clientId);
    }
    if (!info.sessionToken.isEmpty()) {
      m_sessionTokens.remove(info.sessionToken);
    }
    m_clients.remove(socket);
    socket->close();
  } else {
    sendResponse(socket, "ERROR", {{"reason", "Unknown command"}});
  }
}

void ClassServer::handleAuthRequest(QTcpSocket *socket, const QJsonObject &authData) {
  QString password = authData["password"].toString();

  ClientInfo &info = m_clients[socket];
  info.lastHeartbeat = QDateTime::currentMSecsSinceEpoch();

  if (password != m_password) {
    qWarning() << "Authentication failed: invalid password";
    sendResponse(socket, "AUTH_RESPONSE", {{"success", false}, {"reason", "Invalid password"}});
    return;
  }

  QString sessionToken = QUuid::createUuid().toString().remove("{").remove("}").remove("-");
  info.sessionToken = sessionToken;
  info.authenticated = true;
  m_sessionTokens[sessionToken] = socket;

  TEACHER_DEBUG << "Authentication successful, session token:" << sessionToken;
  sendResponse(socket, "AUTH_RESPONSE", {{"success", true}, {"sessionToken", sessionToken}, {"reason", "Password verified"}});
}

void ClassServer::handleSignInRequest(QTcpSocket *socket, const QJsonObject &signInData) {
  QString sessionToken = signInData["sessionToken"].toString();
  QString classCode = signInData["classCode"].toString();
  QString studentId = signInData["studentId"].toString();
  QString studentName = signInData["studentName"].toString();
  QString password = signInData["password"].toString();

  if (!m_clients.contains(socket)) {
    sendResponse(socket, "SIGN_IN_RESPONSE", {{"success", false}, {"reason", "Invalid connection"}});
    return;
  }

  ClientInfo &info = m_clients[socket];
  info.lastHeartbeat = QDateTime::currentMSecsSinceEpoch();

  // Log incoming sign-in payload for debugging class matching issues
  TEACHER_DEBUG << "SignIn request data:" << QJsonDocument(signInData).toJson(QJsonDocument::Compact);

  if (!info.authenticated) {
    qWarning() << "Sign in failed: client not authenticated";
    sendResponse(socket, "SIGN_IN_RESPONSE", {{"success", false}, {"reason", "Not authenticated"}});
    return;
  }

  if (!m_sessionTokens.contains(sessionToken) || m_sessionTokens[sessionToken] != socket) {
    qWarning() << "Sign in failed: invalid session token";
    sendResponse(socket, "SIGN_IN_RESPONSE", {{"success", false}, {"reason", "Invalid session token"}});
    return;
  }

  QString error;
  StudentMgmtService service;
  QStringList classes = service.classNames(m_groupName, &error);
  TEACHER_DEBUG << "Available classes for group" << m_groupName << ":" << classes;
  if (!error.isEmpty()) {
    qWarning() << "Server error getting class names:" << error;
    sendResponse(socket, "SIGN_IN_RESPONSE", {{"success", false}, {"reason", "Server error"}});
    return;
  }

  bool classFound = false;
  QString className;

  // Prefer explicit grade/class fields if provided by client
  QString grade = signInData["grade"].toString();
  QString cls = signInData["class"].toString();

  if (!grade.isEmpty() && !cls.isEmpty()) {
    const QString candidate1 = cls;
    const QString candidate2 = grade + cls;
    const QString candidate3 = QString("%1-%2").arg(grade, cls);
    for (const QString &c : classes) {
      if (c == candidate1 || c == candidate2 || c == candidate3) {
        classFound = true;
        className = c;
        TEACHER_DEBUG << "Matched class by grade/class exactly:" << className;
        break;
      }
    }
  } else {
    // Backward-compatible behavior: match by classCode prefix
    for (const QString &c : classes) {
      if (c.startsWith(classCode)) {
        classFound = true;
        className = c;
        break;
      }
    }
  }

  if (!classFound) {
    qWarning() << "Sign in failed: class not found for code" << classCode;
    TEACHER_DEBUG << "Class not found. Requested code:" << classCode << "Available classes:" << classes.join(",");
    sendResponse(socket, "SIGN_IN_RESPONSE", {{"success", false}, {"reason", "Class not found"}});
    return;
  }

  QList<teacher::StudentRecord> students = service.students(m_groupName, className, &error);
  if (!error.isEmpty()) {
    qWarning() << "Server error getting students:" << error;
    sendResponse(socket, "SIGN_IN_RESPONSE", {{"success", false}, {"reason", "Server error"}});
    return;
  }

  bool studentFound = false;
  bool passwordMatch = false;
  for (const teacher::StudentRecord &student : students) {
    if (student.studentId == studentId && student.name == studentName) {
      studentFound = true;
      passwordMatch = (student.password == password);
      break;
    }
  }

  if (!studentFound) {
    qWarning() << "Sign in failed: student not found" << studentId << studentName;
    sendResponse(socket, "SIGN_IN_RESPONSE", {{"success", false}, {"reason", "Student not found in class"}});
    return;
  }

  if (!passwordMatch) {
    qWarning() << "Sign in failed: password mismatch for" << studentId;
    sendResponse(socket, "SIGN_IN_RESPONSE", {{"success", false}, {"reason", "Incorrect password"}});
    return;
  }

  info.clientId = studentId + ":" + studentName;
  info.studentId = studentId;
  info.studentName = studentName;
  info.classCode = classCode;
  info.signedIn = true;
  info.lastHeartbeat = QDateTime::currentMSecsSinceEpoch();

  // If server-side ignore set contains this studentId, mark info.ignored and notify UI
  if (m_ignoredStudentIds.contains(studentId)) {
    info.ignored = true;
    emit studentIgnoredChanged(info.clientId, true);
  }

  m_state = ServerState::SS4_CONNECTED;
  emit stateChanged(m_state);
  emit clientConnected(info.clientId);

  TEACHER_DEBUG << "Sign in successful for" << studentName << "(" << studentId << ")";
  sendResponse(socket, "SIGN_IN_RESPONSE", {
    {"success", true}, 
    {"clientId", info.clientId}, 
    {"className", className},
    {"reason", "Sign in successful"}
  });
}

void ClassServer::sendResponse(QTcpSocket *socket, const QString &type, const QJsonObject &data) {
  if (!socket || !socket->isOpen()) {
    return;
  }

  QJsonObject response;
  response["type"] = type;
  response["timestamp"] = QDateTime::currentMSecsSinceEpoch();
  response["data"] = data;

  QJsonDocument doc(response);
  QByteArray payload = doc.toJson(QJsonDocument::Compact);
  payload.append('\n');
  socket->write(payload);
  socket->flush();
}

bool ClassServer::sendCommandToClient(const QString &clientIdOrStudentId, const QString &type, const QJsonObject &data) {
  for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
    ClientInfo &info = it.value();
    if (!info.socket) continue;
    if (info.clientId == clientIdOrStudentId || info.studentId == clientIdOrStudentId) {
      sendResponse(info.socket, type, data);
      TEACHER_DEBUG << "Sent command" << type << "to" << info.clientId;
      return true;
    }
  }
  return false;
}

bool ClassServer::disconnectClient(const QString &clientIdOrStudentId, const QString &reason) {
  for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
    ClientInfo info = it.value();
    if (!info.socket) continue;
    if (info.clientId == clientIdOrStudentId || info.studentId == clientIdOrStudentId) {
      sendResponse(info.socket, "DISCONNECT", {{"reason", reason}});
      info.socket->close();
      TEACHER_DEBUG << "Disconnected client" << info.clientId << "reason:" << reason;
      return true;
    }
  }
  return false;
}

bool ClassServer::ignoreStudent(const QString &clientIdOrStudentId) {
  QString sid = clientIdOrStudentId;
  if (sid.contains(':')) sid = sid.section(':', 0, 0);
  if (sid.isEmpty()) return false;
  if (m_ignoredStudentIds.contains(sid)) return false;
  m_ignoredStudentIds.insert(sid);
  // Mark connected client infos as ignored
  for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
    ClientInfo &info = it.value();
    if (info.studentId == sid) {
      info.ignored = true;
      QString clientId = info.clientId.isEmpty() ? sid : info.clientId;
      emit studentIgnoredChanged(clientId, true);
    }
  }
  TEACHER_DEBUG << "Ignored student" << sid;
  return true;
}

bool ClassServer::unignoreStudent(const QString &clientIdOrStudentId) {
  QString sid = clientIdOrStudentId;
  if (sid.contains(':')) sid = sid.section(':', 0, 0);
  if (sid.isEmpty()) return false;
  if (!m_ignoredStudentIds.contains(sid)) return false;
  m_ignoredStudentIds.remove(sid);
  for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
    ClientInfo &info = it.value();
    if (info.studentId == sid) {
      info.ignored = false;
      QString clientId = info.clientId.isEmpty() ? sid : info.clientId;
      emit studentIgnoredChanged(clientId, false);
    }
  }
  TEACHER_DEBUG << "Unignored student" << sid;
  return true;
}

bool ClassServer::isStudentIgnored(const QString &clientIdOrStudentId) const {
  QString sid = clientIdOrStudentId;
  if (sid.contains(':')) sid = sid.section(':', 0, 0);
  if (sid.isEmpty()) return false;
  if (m_ignoredStudentIds.contains(sid)) return true;
  // check connected clients
  for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
    const ClientInfo &info = it.value();
    if (info.studentId == sid && info.ignored) return true;
  }
  return false;
}

void ClassServer::setAllowPublicChat(bool allow) {
  m_allowPublicChat = allow;
  TEACHER_DEBUG << "setAllowPublicChat:" << allow;
}

void ClassServer::broadcastChat(const QString &from, const QString &message) {
  QJsonObject data;
  data["from"] = from;
  data["message"] = message;
  for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
    ClientInfo &info = it.value();
    if (!info.socket) continue;
    if (info.signedIn) {
      sendResponse(info.socket, "CHAT", data);
    }
  }
  emit chatMessageReceived(from, message);
  TEACHER_DEBUG << "Broadcast chat from" << from << ":" << message;
}
