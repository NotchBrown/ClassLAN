#include "server/class_server.h"
#include "service/student_mgmt_service.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDateTime>
#include <QFile>
#include <QDir>
#include <QProcess>
#include <QSslCertificate>
#include <QSslKey>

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

  if (!loadSslCertificate()) {
    m_state = ServerState::SS5_ERROR;
    emit stateChanged(m_state);
    return false;
  }

  if (!m_server.listen(QHostAddress::Any, port)) {
    m_state = ServerState::SS5_ERROR;
    emit stateChanged(m_state);
    return false;
  }

  m_state = ServerState::SS2_WAITING;
  emit stateChanged(m_state);
  m_heartbeatTimer.start(kHeartbeatInterval);

  return true;
}

void ClassServer::stopServer() {
  m_heartbeatTimer.stop();
  
  for (auto &client : m_clients) {
    if (client.socket) {
      sendResponse(client.socket, "DISCONNECT", {});
      client.socket->close();
      client.socket->deleteLater();
    }
  }
  m_clients.clear();
  
  m_server.close();
  m_state = ServerState::SS0_STOPPED;
  emit stateChanged(m_state);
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

bool ClassServer::loadSslCertificate() {
  QString certPath = QCoreApplication::applicationDirPath() + "/cert.pem";
  QString keyPath = QCoreApplication::applicationDirPath() + "/key.pem";
  
  QFile certFile(certPath);
  QFile keyFile(keyPath);
  
  if (certFile.open(QIODevice::ReadOnly) && keyFile.open(QIODevice::ReadOnly)) {
    m_certificate = QSslCertificate(&certFile, QSsl::Pem);
    m_privateKey = QSslKey(&keyFile, QSsl::Rsa, QSsl::Pem);
    certFile.close();
    keyFile.close();
    
    if (!m_certificate.isNull() && !m_privateKey.isNull()) {
      return true;
    }
  }
  
  return generateSelfSignedCertificate();
}

bool ClassServer::generateSelfSignedCertificate() {
  QString certPath = QCoreApplication::applicationDirPath() + "/cert.pem";
  QString keyPath = QCoreApplication::applicationDirPath() + "/key.pem";
  
  QString cmd = QString("openssl req -x509 -newkey rsa:2048 -nodes -keyout \"%1\" -out \"%2\" -days 365 -subj \"/CN=ClassLAN-Server\"").arg(keyPath, certPath);
  
  QProcess process;
  process.start(cmd);
  if (!process.waitForFinished(5000)) {
    return false;
  }
  
  QFile certFile(certPath);
  QFile keyFile(keyPath);
  
  if (!certFile.open(QIODevice::ReadOnly) || !keyFile.open(QIODevice::ReadOnly)) {
    return false;
  }
  
  m_certificate = QSslCertificate(&certFile, QSsl::Pem);
  m_privateKey = QSslKey(&keyFile, QSsl::Rsa, QSsl::Pem);
  
  certFile.close();
  keyFile.close();
  
  return !m_certificate.isNull() && !m_privateKey.isNull();
}

void ClassServer::onNewConnection() {
  QTcpSocket *socket = m_server.nextPendingConnection();
  if (!socket) return;

  auto *sslSocket = new QSslSocket(this);
  sslSocket->setSocketDescriptor(socket->socketDescriptor());
  socket->setParent(nullptr);
  
  sslSocket->setLocalCertificate(m_certificate);
  sslSocket->setPrivateKey(m_privateKey);
  sslSocket->startServerEncryption();

  connect(sslSocket, &QSslSocket::sslErrors, this, &ClassServer::onSslErrors);
  connect(sslSocket, &QSslSocket::readyRead, this, &ClassServer::onReadyRead);
  connect(sslSocket, &QSslSocket::disconnected, this, &ClassServer::onDisconnected);

  ClientInfo info;
  info.socket = sslSocket;
  info.authenticated = false;
  info.lastHeartbeat = QDateTime::currentMSecsSinceEpoch();
  m_clients[sslSocket] = info;
}

void ClassServer::onSslErrors(const QList<QSslError> &errors) {
  QSslSocket *socket = qobject_cast<QSslSocket*>(sender());
  if (socket) {
    socket->ignoreSslErrors();
  }
}

void ClassServer::onReadyRead() {
  QSslSocket *socket = qobject_cast<QSslSocket*>(sender());
  if (!socket || !m_clients.contains(socket)) {
    return;
  }

  QByteArray data = socket->readAll();
  processMessage(socket, data);
}

void ClassServer::onDisconnected() {
  QSslSocket *socket = qobject_cast<QSslSocket*>(sender());
  if (!socket || !m_clients.contains(socket)) {
    return;
  }

  ClientInfo info = m_clients[socket];
  QString clientId = info.clientId;
  
  if (info.authenticated) {
    emit clientDisconnected(clientId);
  }
  
  m_clients.remove(socket);
  socket->deleteLater();
}

void ClassServer::onHeartbeatTimer() {
  qint64 now = QDateTime::currentMSecsSinceEpoch();
  
  QList<QSslSocket*> toRemove;
  
  for (auto it = m_clients.begin(); it != m_clients.end(); ++it) {
    ClientInfo &info = it.value();
    
    if (!info.authenticated) {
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
  
  for (QSslSocket *socket : toRemove) {
    if (m_clients.contains(socket)) {
      m_clients[socket].socket->close();
      m_clients.remove(socket);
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
    sendResponse(socket, "ERROR", {{"reason", "Invalid JSON"}});
    return;
  }

  if (!doc.isObject()) {
    sendResponse(socket, "ERROR", {{"reason", "Invalid format"}});
    return;
  }

  QJsonObject obj = doc.object();
  QString type = obj["type"].toString();
  
  if (type == "AUTH_REQUEST") {
    authenticateClient(socket, obj);
  } else if (type == "HEARTBEAT") {
    ClientInfo &info = m_clients[socket];
    info.lastHeartbeat = QDateTime::currentMSecsSinceEpoch();
    sendResponse(socket, "HEARTBEAT", {});
  } else if (type == "DISCONNECT") {
    ClientInfo info = m_clients[socket];
    emit clientDisconnected(info.clientId);
    m_clients.remove(socket);
    socket->close();
  } else {
    sendResponse(socket, "ERROR", {{"reason", "Unknown command"}});
  }
}

void ClassServer::sendResponse(QSslSocket *socket, const QString &type, const QJsonObject &data) {
  if (!socket || !socket->isOpen()) {
    return;
  }

  QJsonObject response;
  response["type"] = type;
  response["timestamp"] = QDateTime::currentMSecsSinceEpoch();
  response["data"] = data;

  QJsonDocument doc(response);
  socket->write(doc.toJson(QJsonDocument::Compact));
  socket->flush();
}

void ClassServer::authenticateClient(QSslSocket *socket, const QJsonObject &authData) {
  QString password = authData["password"].toString();
  QString studentId = authData["studentId"].toString();
  QString studentName = authData["studentName"].toString();
  QString classCode = authData["classCode"].toString();

  m_state = ServerState::SS3_AUTHENTICATING;
  emit stateChanged(m_state);

  if (password != m_password) {
    sendResponse(socket, "AUTH_RESPONSE", {{"success", false}, {"reason", "Invalid password"}});
    emit authenticationFailed(studentId + ":" + studentName, "Invalid password");
    return;
  }

  QString error;
  StudentMgmtService service;
  
  QStringList classes = service.classNames(m_groupName, &error);
  if (!error.isEmpty()) {
    sendResponse(socket, "AUTH_RESPONSE", {{"success", false}, {"reason", "Server error"}});
    emit authenticationFailed(studentId + ":" + studentName, "Server error");
    return;
  }

  bool found = false;
  for (const QString &className : classes) {
    if (className.startsWith(classCode)) {
      QList<teacher::StudentRecord> students = service.students(m_groupName, className, &error);
      if (error.isEmpty()) {
        for (const teacher::StudentRecord &student : students) {
          if (student.studentId == studentId && student.name == studentName) {
            found = true;
            break;
          }
        }
      }
      if (found) break;
    }
  }

  if (!found) {
    sendResponse(socket, "AUTH_RESPONSE", {{"success", false}, {"reason", "Student not found in class"}});
    emit authenticationFailed(studentId + ":" + studentName, "Student not found");
    return;
  }

  ClientInfo &info = m_clients[socket];
  info.clientId = studentId + ":" + studentName;
  info.studentId = studentId;
  info.studentName = studentName;
  info.classCode = classCode;
  info.authenticated = true;
  info.lastHeartbeat = QDateTime::currentMSecsSinceEpoch();

  m_state = ServerState::SS4_CONNECTED;
  emit stateChanged(m_state);
  emit clientConnected(info.clientId);

  sendResponse(socket, "AUTH_RESPONSE", {{"success", true}, {"clientId", info.clientId}});
}