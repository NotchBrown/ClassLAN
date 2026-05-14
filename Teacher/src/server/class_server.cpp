#include "server/class_server.h"
#include "service/student_mgmt_service.h"
#include "main.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDateTime>
#include <QUuid>
#include <QRegularExpression>
#include <QDebug>
#include <QStandardPaths>
#include <QDir>
#include <QSettings>

ClassServer::ClassServer(QObject *parent) : QObject(parent) {
  connect(&m_server, &QSslServer::newConnection, this, &ClassServer::onNewConnection);
  connect(&m_server, &QTcpServer::acceptError, this, [this](QAbstractSocket::SocketError socketError) {
    TEACHER_DEBUG << "Server accept error:" << socketError << "-" << m_server.errorString();
    qDebug() << "[DEBUG] Server accept error:" << socketError << "-" << m_server.errorString();
  });
  connect(&m_server, &QTcpServer::pendingConnectionAvailable, this, [this]() {
    TEACHER_DEBUG << "Pending connection available";
    qDebug() << "[DEBUG] Pending connection available, checking for pending connections...";
    // Manually check for pending connections since newConnection may not fire
    while (m_server.hasPendingConnections()) {
      qDebug() << "[DEBUG] Found pending connection, attempting to accept";
      QSslSocket *socket = dynamic_cast<QSslSocket*>(m_server.nextPendingConnection());
      if (socket) {
        qDebug() << "[DEBUG] Got QSslSocket from pending connections";
        // Call the connection handler directly
        handleNewClientConnection(socket);
      } else {
        qDebug() << "[DEBUG] nextPendingConnection returned null or not QSslSocket";
      }
    }
  });
  connect(&m_heartbeatTimer, &QTimer::timeout, this, &ClassServer::onHeartbeatTimer);
}

ClassServer::~ClassServer() {
  stopServer();
}

bool ClassServer::loadSslCertificate() {
  QSettings settings("ClassLAN", "Teacher");
  QString defaultCert = settings.value("Certificate/default", "default").toString();
  
  TEACHER_DEBUG << "Loading SSL certificate, default cert:" << defaultCert;
  qDebug() << "[DEBUG] Loading SSL certificate, default cert:" << defaultCert;
  
  QString certPath = teacher::appDataTeacherDirPath() + "/cert/" + defaultCert + ".crt";
  QString keyPath = teacher::appDataTeacherDirPath() + "/cert/" + defaultCert + ".key";

  TEACHER_DEBUG << "Certificate path:" << certPath;
  TEACHER_DEBUG << "Key path:" << keyPath;
  qDebug() << "[DEBUG] Certificate path:" << certPath;
  qDebug() << "[DEBUG] Key path:" << keyPath;

  QFile certFile(certPath);
  QFile keyFile(keyPath);

  if (!certFile.exists() || !keyFile.exists()) {
    TEACHER_DEBUG << "SSL certificate files not found, skipping SSL";
    TEACHER_DEBUG << "Cert file exists:" << certFile.exists();
    TEACHER_DEBUG << "Key file exists:" << keyFile.exists();
    qDebug() << "[DEBUG] SSL certificate files not found, skipping SSL";
    qDebug() << "[DEBUG] Cert file exists:" << certFile.exists();
    qDebug() << "[DEBUG] Key file exists:" << keyFile.exists();
    return false;
  }

  if (!certFile.open(QIODevice::ReadOnly)) {
    TEACHER_DEBUG << "Failed to open certificate file:" << certPath;
    return false;
  }

  if (!keyFile.open(QIODevice::ReadOnly)) {
    TEACHER_DEBUG << "Failed to open key file:" << keyPath;
    return false;
  }

  QSslCertificate cert(&certFile, QSsl::Pem);
  QSslKey key(&keyFile, QSsl::Rsa);

  if (cert.isNull()) {
    TEACHER_DEBUG << "Invalid certificate";
    return false;
  }

  if (key.isNull()) {
    TEACHER_DEBUG << "Invalid private key";
    return false;
  }

  QSslConfiguration sslConfig = QSslConfiguration::defaultConfiguration();
  sslConfig.setLocalCertificate(cert);
  sslConfig.setPrivateKey(key);
  sslConfig.setProtocol(QSsl::TlsV1_2OrLater);
  
  m_server.setSslConfiguration(sslConfig);
  TEACHER_DEBUG << "SSL certificate loaded successfully";
  return true;
}

bool ClassServer::startServer(int port, const QString &password, const QString &groupName) {
  qDebug() << "[DEBUG] startServer called with port:" << port << ", group:" << groupName;
  
  if (m_state != ServerState::SS0_STOPPED) {
    TEACHER_DEBUG << "Server already running, cannot start";
    qDebug() << "[DEBUG] Server already running, cannot start";
    return false;
  }

  m_password = password;
  m_groupName = groupName;
  m_state = ServerState::SS1_STARTING;
  emit stateChanged(m_state);

  qDebug() << "[DEBUG] Calling loadSslCertificate...";
  bool sslLoaded = loadSslCertificate();
  TEACHER_DEBUG << "SSL certificate loaded:" << sslLoaded;
  qDebug() << "[DEBUG] SSL certificate loaded:" << sslLoaded;

  if (!sslLoaded) {
    TEACHER_DEBUG << "Cannot start server without SSL certificate";
    qDebug() << "[DEBUG] Cannot start server without SSL certificate";
    m_state = ServerState::SS5_ERROR;
    emit stateChanged(m_state);
    return false;
  }

  // For QSslServer, we MUST set SSL configuration BEFORE calling listen()
  // Otherwise, newConnection signal will not be emitted after TLS handshake
  qDebug() << "[DEBUG] Setting SSL configuration before listen...";
  QSslConfiguration sslConfig = QSslConfiguration::defaultConfiguration();
  
  // Load certificate and key from files
  QSettings settings("ClassLAN", "Teacher");
  QString defaultCert = settings.value("Certificate/default", "default").toString();
  QString certPath = teacher::appDataTeacherDirPath() + "/cert/" + defaultCert + ".crt";
  QString keyPath = teacher::appDataTeacherDirPath() + "/cert/" + defaultCert + ".key";
  
  QFile certFile(certPath);
  QFile keyFile(keyPath);
  
  if (certFile.open(QIODevice::ReadOnly) && keyFile.open(QIODevice::ReadOnly)) {
    QSslCertificate certificate(&certFile, QSsl::Pem);
    QSslKey privateKey(&keyFile, QSsl::Rsa, QSsl::Pem);
    
    sslConfig.setLocalCertificate(certificate);
    sslConfig.setPrivateKey(privateKey);
    sslConfig.setProtocol(QSsl::TlsV1_2OrLater);
    
    m_server.setSslConfiguration(sslConfig);
    qDebug() << "[DEBUG] SSL configuration set successfully";
  } else {
    qDebug() << "[DEBUG] Failed to set SSL configuration";
    m_state = ServerState::SS5_ERROR;
    emit stateChanged(m_state);
    return false;
  }

  TEACHER_DEBUG << "Attempting to listen on port" << port;
  qDebug() << "[DEBUG] Attempting to listen on port" << port;
  
  if (!m_server.listen(QHostAddress::Any, port)) {
    qWarning() << "Failed to listen on port" << port << ":" << m_server.errorString();
    m_state = ServerState::SS5_ERROR;
    emit stateChanged(m_state);
    return false;
  }

  TEACHER_DEBUG << "Server is now listening on port" << port;
  TEACHER_DEBUG << "Listening on address:" << m_server.serverAddress().toString();
  TEACHER_DEBUG << "Server state:" << m_server.isListening();
  TEACHER_DEBUG << "Server error string:" << m_server.errorString();
  TEACHER_DEBUG << "Server max pending connections:" << m_server.maxPendingConnections();
  
  qDebug() << "[DEBUG] Server is now listening on port" << port;
  qDebug() << "[DEBUG] Listening on address:" << m_server.serverAddress().toString();
  qDebug() << "[DEBUG] Server state (isListening):" << m_server.isListening();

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
  QSslSocket *socket = qobject_cast<QSslSocket*>(m_server.nextPendingConnection());
  if (!socket) {
    qDebug() << "[DEBUG] onNewConnection: nextPendingConnection returned null";
    return;
  }
  
  qDebug() << "[DEBUG] onNewConnection: Got socket from nextPendingConnection";
  handleNewClientConnection(socket);
}

void ClassServer::handleNewClientConnection(QSslSocket *socket) {
  if (!socket) {
    qDebug() << "[DEBUG] handleNewClientConnection: socket is null";
    return;
  }

  connect(socket, &QSslSocket::readyRead, this, &ClassServer::onReadyRead);
  connect(socket, &QSslSocket::disconnected, this, &ClassServer::onDisconnected);
  connect(socket, &QSslSocket::sslErrors, this, &ClassServer::onSslErrors);

  // Log when TLS handshake completes for this client (debug-only via TEACHER_DEBUG)
  connect(socket, &QSslSocket::encrypted, this, &ClassServer::onClientEncrypted);

  ClientInfo info;
  info.socket = socket;
  info.authenticated = false;
  info.signedIn = false;
  info.lastHeartbeat = QDateTime::currentMSecsSinceEpoch();
  m_clients[socket] = info;
  
  m_readBuffers[socket].clear();
  
  TEACHER_DEBUG << "New client connected from" << socket->peerAddress().toString() << ":" << socket->peerPort();
  qDebug() << "[DEBUG] New client connected from" << socket->peerAddress().toString() << ":" << socket->peerPort();
}

void ClassServer::onSslErrors(const QList<QSslError> &errors) {
  QSslSocket *socket = qobject_cast<QSslSocket*>(sender());
  if (!socket) return;

  TEACHER_DEBUG << "SSL errors occurred for client:" << socket->peerAddress().toString();
  TEACHER_DEBUG << "Number of errors:" << errors.size();
  
  for (const QSslError &error : errors) {
    TEACHER_DEBUG << "SSL error code:" << error.error() << "-" << error.errorString();
  }
  
  socket->ignoreSslErrors();
  TEACHER_DEBUG << "SSL errors ignored, connection will continue";
}

void ClassServer::onClientEncrypted() {
  QSslSocket *socket = qobject_cast<QSslSocket*>(sender());
  if (!socket) return;

  TEACHER_DEBUG << "TLS handshake completed for client from" << socket->peerAddress().toString() << ":" << socket->peerPort();
}

void ClassServer::onReadyRead() {
  QSslSocket *socket = qobject_cast<QSslSocket*>(sender());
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
  QSslSocket *socket = qobject_cast<QSslSocket*>(sender());
  if (!socket || !m_clients.contains(socket)) {
    return;
  }

  ClientInfo info = m_clients[socket];
  QString clientId = info.clientId;
  QString studentId = info.studentId;
  
  if (info.signedIn) {
    emit clientDisconnected(clientId, studentId);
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
  
  QList<QSslSocket*> toRemove;
  
  for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
    ClientInfo &info = it.value();
    
    if (!info.authenticated && !info.signedIn) {
      if (now - info.lastHeartbeat > 10000) {
        toRemove.append(it.key());
      }
      continue;
    }
    
    if (now - info.lastHeartbeat > kHeartbeatTimeout) {
      emit heartbeatTimeout(info.clientId, info.studentId);
      toRemove.append(it.key());
    }
  }
  
  for (QSslSocket *socket : toRemove) {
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

void ClassServer::processMessage(QSslSocket *socket, const QByteArray &data) {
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
  qint64 timestamp = obj["timestamp"].toInt();
  
  m_clients[socket].lastHeartbeat = QDateTime::currentMSecsSinceEpoch();

  if (type == "AUTH_REQUEST") {
    handleAuthRequest(socket, obj["data"].toObject());
  } else if (type == "SIGN_IN_REQUEST") {
    handleSignInRequest(socket, obj["data"].toObject());
  } else if (type == "HEARTBEAT") {
    // Handle hand raise state from heartbeat
    bool handRaised = obj["data"].toObject()["handRaised"].toBool(false);
    if (!m_clients[socket].ignored && m_clients[socket].handRaised != handRaised) {
      m_clients[socket].handRaised = handRaised;
      QString clientId = m_clients[socket].clientId;
      QString studentId = m_clients[socket].studentId;
      QString studentName = m_clients[socket].studentName;
      emit studentHandStateChanged(clientId, studentId, studentName, handRaised);
    }
    // Update last heartbeat time
    m_clients[socket].lastHeartbeat = QDateTime::currentMSecsSinceEpoch();
    sendResponse(socket, "HEARTBEAT_RESPONSE", {});
  } else if (type == "CHAT_MESSAGE") {
    if (m_allowPublicChat && !m_clients[socket].ignored) {
      QString from = obj["data"].toObject()["from"].toString();
      QString message = obj["data"].toObject()["message"].toString();
      emit chatMessageReceived(from, message);
      broadcastChat(from, message);
    }
  } else if (type == "HAND_RAISE") {
    bool raised = obj["data"].toObject()["raised"].toBool();
    QString clientId = m_clients[socket].clientId;
    QString studentId = m_clients[socket].studentId;
    QString studentName = m_clients[socket].studentName;
    if (!m_clients[socket].ignored) {
      m_clients[socket].handRaised = raised;
      emit studentHandStateChanged(clientId, studentId, studentName, raised);
    }
  } else if (type == "SCREEN_CAPTURE") {
    // Handle screen capture from student (only if not ignored)
    if (m_clients[socket].ignored) {
      // Silently discard - ignored students should not send screen captures
      return;
    }
    
    QString clientId = m_clients[socket].clientId;
    QString studentId = m_clients[socket].studentId;
    
    QJsonObject data = obj["data"].toObject();
    QString imageBase64 = data["image"].toString();
    int width = data["width"].toInt(1920);
    int height = data["height"].toInt(1080);
    
    // Decode base64 image data
    QByteArray jpegData = QByteArray::fromBase64(imageBase64.toLatin1());
    
    // Cache the latest screen image
    ClassServer::ScreenImage &cachedImage = m_clientScreens[clientId];
    cachedImage.jpegData = jpegData;
    cachedImage.width = width;
    cachedImage.height = height;
    cachedImage.timestamp = QDateTime::currentMSecsSinceEpoch();
    
    // Emit signal for UI to update
    emit screenCaptureReceived(clientId, studentId, jpegData, width, height);
  } else {
    sendResponse(socket, "ERROR", {{"reason", "Unknown command: " + type}});
  }
}

void ClassServer::sendResponse(QSslSocket *socket, const QString &type, const QJsonObject &data) {
  // For SSL connections, we need both ConnectedState AND isEncrypted()
  if (!socket || socket->state() != QAbstractSocket::ConnectedState || !socket->isEncrypted()) {
    qDebug() << "[DEBUG] Cannot send response - Socket:" << (socket ? "valid" : "null")
             << ", State:" << (socket ? QString::number(socket->state()) : "N/A")
             << ", Encrypted:" << (socket ? socket->isEncrypted() : false);
    return;
  }

  QJsonObject response;
  response["type"] = type;
  response["timestamp"] = QDateTime::currentMSecsSinceEpoch();
  response["data"] = data;

  QJsonDocument doc(response);
  QByteArray bytes = doc.toJson(QJsonDocument::Compact);
  bytes.append('\n');
  
  socket->write(bytes);
}

void ClassServer::handleAuthRequest(QSslSocket *socket, const QJsonObject &authData) {
  QString password = authData["password"].toString();
  
  TEACHER_DEBUG << "Received AUTH_REQUEST from" << socket->peerAddress().toString();
  TEACHER_DEBUG << "Password received (length):" << password.length();
  TEACHER_DEBUG << "Expected password (length):" << m_password.length();
  
  if (password == m_password) {
    QString sessionToken = QUuid::createUuid().toString().remove("{").remove("}").remove("-");
    
    m_clients[socket].sessionToken = sessionToken;
    m_clients[socket].authenticated = true;
    m_sessionTokens[sessionToken] = socket;
    
    m_state = ServerState::SS3_AUTHENTICATING;
    emit stateChanged(m_state);
    
    sendResponse(socket, "AUTH_RESPONSE", {{"success", true}, {"sessionToken", sessionToken}, {"groupName", m_groupName}});
    TEACHER_DEBUG << "Client authenticated, session token:" << sessionToken;
  } else {
    TEACHER_DEBUG << "Authentication failed: password mismatch";
    sendResponse(socket, "AUTH_RESPONSE", {{"success", false}, {"reason", "Invalid password"}});
    emit authenticationFailed("unknown", "Invalid password");
  }
}

void ClassServer::handleSignInRequest(QSslSocket *socket, const QJsonObject &signInData) {
  QString sessionToken = signInData["sessionToken"].toString();
  QString studentId = signInData["studentId"].toString();
  QString studentName = signInData["studentName"].toString();
  QString classCode = signInData["classCode"].toString();

  if (!m_sessionTokens.contains(sessionToken)) {
    sendResponse(socket, "SIGN_IN_RESPONSE", {{"success", false}, {"reason", "Invalid session token"}});
    return;
  }

  if (m_ignoredStudentIds.contains(studentId)) {
    sendResponse(socket, "SIGN_IN_RESPONSE", {{"success", false}, {"reason", "Student is ignored"}});
    return;
  }

  QString clientId = QUuid::createUuid().toString().remove("{").remove("}").remove("-");
  
  m_clients[socket].clientId = clientId;
  m_clients[socket].studentId = studentId;
  m_clients[socket].studentName = studentName;
  m_clients[socket].classCode = classCode;
  m_clients[socket].signedIn = true;
  
  m_state = ServerState::SS4_CONNECTED;
  emit stateChanged(m_state);
  emit clientConnected(clientId, studentId, studentName);
  
  // Send SIGN_IN_RESPONSE
  sendResponse(socket, "SIGN_IN_RESPONSE", {{"success", true}, {"clientId", clientId}, {"className", m_groupName}, {"studentName", studentName}});
  
  // Send current screen config to the newly signed-in student
  QJsonObject configData;
  configData["interval"] = m_screenConfig.intervalMs;
  configData["quality"] = m_screenConfig.jpgQuality;
  sendResponse(socket, "SCREEN_CONFIG", configData);
  
  TEACHER_DEBUG << "Student signed in:" << studentName << "(" << studentId << ")";
}

bool ClassServer::sendCommandToClient(const QString &clientIdOrStudentId, const QString &type, const QJsonObject &data) {
  for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
    const ClientInfo &info = it.value();
    if (info.clientId == clientIdOrStudentId || info.studentId == clientIdOrStudentId) {
      sendResponse(info.socket, type, data);
      return true;
    }
  }
  return false;
}

bool ClassServer::disconnectClient(const QString &clientIdOrStudentId, const QString &reason) {
  for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
    ClientInfo &info = it.value();
    if (info.clientId == clientIdOrStudentId || info.studentId == clientIdOrStudentId) {
      sendResponse(info.socket, "DISCONNECT", {{"reason", reason.isEmpty() ? "Disconnected by server" : reason}});
      info.socket->close();
      return true;
    }
  }
  return false;
}

bool ClassServer::ignoreStudent(const QString &clientIdOrStudentId) {
  for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
    ClientInfo &info = it.value();
    if (info.clientId == clientIdOrStudentId || info.studentId == clientIdOrStudentId) {
      info.ignored = true;
      m_ignoredStudentIds.insert(info.studentId);
      emit studentIgnoredChanged(info.clientId, info.studentId, true);
      return true;
    }
  }
  return false;
}

bool ClassServer::unignoreStudent(const QString &clientIdOrStudentId) {
  for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
    ClientInfo &info = it.value();
    if (info.clientId == clientIdOrStudentId || info.studentId == clientIdOrStudentId) {
      info.ignored = false;
      m_ignoredStudentIds.remove(info.studentId);
      emit studentIgnoredChanged(info.clientId, info.studentId, false);
      return true;
    }
  }
  return false;
}

bool ClassServer::isStudentIgnored(const QString &clientIdOrStudentId) const {
  for (const auto &info : m_clients) {
    if (info.clientId == clientIdOrStudentId || info.studentId == clientIdOrStudentId) {
      return info.ignored;
    }
  }
  return m_ignoredStudentIds.contains(clientIdOrStudentId);
}

void ClassServer::setAllowPublicChat(bool allow) {
  m_allowPublicChat = allow;
}

void ClassServer::setScreenConfig(int intervalMs, int jpgQuality) {
  // Validate and clamp values
  m_screenConfig.intervalMs = qBound(30000, intervalMs, 300000);  // 30s - 5min
  m_screenConfig.jpgQuality = qBound(0, jpgQuality, 100);
  
  // Save original config for restoration when screen view closes
  m_screenConfigOriginal = m_screenConfig;
  
  // Broadcast new config to all signed-in clients
  QJsonObject configData;
  configData["interval"] = m_screenConfig.intervalMs;
  configData["quality"] = m_screenConfig.jpgQuality;
  
  for (auto &client : m_clients) {
    if (client.signedIn && !client.ignored) {
      sendResponse(client.socket, "SCREEN_CONFIG", configData);
    }
  }
}

void ClassServer::sendScreenConfigToClient(QSslSocket *socket) {
  QJsonObject configData;
  configData["interval"] = m_screenConfig.intervalMs;
  configData["quality"] = m_screenConfig.jpgQuality;
  sendResponse(socket, "SCREEN_CONFIG", configData);
}

void ClassServer::requestScreenCapture() {
  // Send SCREEN_CAPTURE_REQUEST to all signed-in and non-ignored clients
  for (auto &client : m_clients) {
    if (client.signedIn && !client.ignored) {
      sendResponse(client.socket, "SCREEN_CAPTURE_REQUEST", QJsonObject());
      TEACHER_DEBUG << "Requested screen capture from client:" << client.clientId;
      qDebug() << "[DEBUG] Requested screen capture from client:" << client.clientId;
    }
  }
}

void ClassServer::setFastScreenRefresh(const QString &clientId, bool enable) {
  if (enable) {
    // Add to active screen view clients
    m_activeScreenViewClients.insert(clientId);
    
    // Temporarily set fast refresh for this specific client (1 second)
    // Find the client socket
    for (auto &client : m_clients) {
      if (client.clientId == clientId && client.signedIn && !client.ignored) {
        QJsonObject fastConfig;
        fastConfig["interval"] = 1000;  // 1 second
        fastConfig["quality"] = m_screenConfig.jpgQuality;
        sendResponse(client.socket, "SCREEN_CONFIG", fastConfig);
        TEACHER_DEBUG << "Set fast screen refresh for client:" << clientId;
        qDebug() << "[DEBUG] Set fast screen refresh (1s) for client:" << clientId;
        break;
      }
    }
  } else {
    // Remove from active screen view clients
    m_activeScreenViewClients.remove(clientId);
    
    // Restore original refresh rate for this specific client
    for (auto &client : m_clients) {
      if (client.clientId == clientId && client.signedIn && !client.ignored) {
        // Send original config
        sendScreenConfigToClient(client.socket);
        TEACHER_DEBUG << "Restored normal screen refresh for client:" << clientId;
        qDebug() << "[DEBUG] Restored normal screen refresh for client:" << clientId;
        break;
      }
    }
  }
}

void ClassServer::broadcastChat(const QString &from, const QString &message) {
  // Broadcast to all signed-in and non-ignored students
  for (const auto &client : m_clients) {
    if (client.signedIn && !client.ignored) {
      sendResponse(client.socket, "CHAT_MESSAGE", {{"from", from}, {"message", message}});
    }
  }
}

void ClassServer::broadcastMessage(const QString &type, const QJsonObject &data) {
  // Broadcast to all signed-in and non-ignored students
  for (const auto &client : m_clients) {
    if (client.signedIn && !client.ignored) {
      sendResponse(client.socket, type, data);
    }
  }
}