#include "client/class_client.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDateTime>

namespace student {

ClassClient::ClassClient(QObject *parent) : QObject(parent) {
  connect(&m_socket, &QSslSocket::connected, this, &ClassClient::onConnected);
  connect(&m_socket, &QSslSocket::sslErrors, this, &ClassClient::onSslErrors);
  connect(&m_socket, &QSslSocket::encrypted, this, &ClassClient::onEncrypted);
  connect(&m_socket, &QSslSocket::readyRead, this, &ClassClient::onReadyRead);
  connect(&m_socket, &QSslSocket::disconnected, this, &ClassClient::onDisconnected);
  connect(&m_socket, &QSslSocket::errorOccurred, this, &ClassClient::onError);
  
  connect(&m_heartbeatTimer, &QTimer::timeout, this, &ClassClient::onHeartbeatTimer);
  connect(&m_connectTimeoutTimer, &QTimer::timeout, this, [this]() {
    m_state = ClientState::CS5_ERROR;
    emit stateChanged(static_cast<int>(m_state));
    emit connectionFailed("Connection timeout");
    m_socket.close();
  });
}

ClassClient::~ClassClient() {
  disconnectFromServer();
}

bool ClassClient::connectToServer(const QString &host, int port, const QString &password, const StudentIdentity &identity) {
  if (m_state != ClientState::CS0_DISCONNECTED) {
    return false;
  }

  m_host = host;
  m_port = port;
  m_password = password;
  m_identity = identity;
  m_clientId.clear();

  m_state = ClientState::CS1_CONNECTING;
  emit stateChanged(static_cast<int>(m_state));

  m_connectTimeoutTimer.start(kConnectTimeout);
  m_socket.connectToHostEncrypted(host, port);

  return true;
}

void ClassClient::disconnectFromServer() {
  if (m_state == ClientState::CS0_DISCONNECTED) {
    return;
  }

  if (m_socket.isOpen()) {
    sendMessage("DISCONNECT", {});
    m_socket.close();
  }

  m_heartbeatTimer.stop();
  m_connectTimeoutTimer.stop();
  
  m_state = ClientState::CS0_DISCONNECTED;
  emit stateChanged(static_cast<int>(m_state));
  emit disconnected();
}

ClassClient::ClientState ClassClient::getState() const {
  return m_state;
}

QString ClassClient::getStateString() const {
  switch (m_state) {
    case ClientState::CS0_DISCONNECTED: return "Disconnected";
    case ClientState::CS1_CONNECTING: return "Connecting";
    case ClientState::CS2_SSL_HANDSHAKE: return "SSL Handshake";
    case ClientState::CS3_AUTHENTICATING: return "Authenticating";
    case ClientState::CS4_CONNECTED: return "Connected";
    case ClientState::CS5_ERROR: return "Error";
    default: return "Unknown";
  }
}

QString ClassClient::getConnectedClientId() const {
  return m_clientId;
}

void ClassClient::onConnected() {
  m_state = ClientState::CS2_SSL_HANDSHAKE;
  emit stateChanged(static_cast<int>(m_state));
}

void ClassClient::onSslErrors(const QList<QSslError> &errors) {
  m_socket.ignoreSslErrors();
}

void ClassClient::onEncrypted() {
  m_connectTimeoutTimer.stop();
  m_state = ClientState::CS3_AUTHENTICATING;
  emit stateChanged(static_cast<int>(m_state));
  authenticate();
}

void ClassClient::onReadyRead() {
  QByteArray data = m_socket.readAll();
  processMessage(data);
}

void ClassClient::onDisconnected() {
  m_heartbeatTimer.stop();
  m_connectTimeoutTimer.stop();
  
  m_state = ClientState::CS0_DISCONNECTED;
  emit stateChanged(static_cast<int>(m_state));
  emit disconnected();
}

void ClassClient::onError(QAbstractSocket::SocketError error) {
  m_connectTimeoutTimer.stop();
  
  m_state = ClientState::CS5_ERROR;
  emit stateChanged(static_cast<int>(m_state));
  
  QString reason;
  switch (error) {
    case QAbstractSocket::ConnectionRefusedError:
      reason = "Connection refused";
      break;
    case QAbstractSocket::RemoteHostClosedError:
      reason = "Remote host closed";
      break;
    case QAbstractSocket::HostNotFoundError:
      reason = "Host not found";
      break;
    case QAbstractSocket::SocketTimeoutError:
      reason = "Connection timeout";
      break;
    default:
      reason = "Connection error";
  }
  
  emit connectionFailed(reason);
}

void ClassClient::onHeartbeatTimer() {
  sendHeartbeat();
}

void ClassClient::sendHeartbeat() {
  if (m_state == ClientState::CS4_CONNECTED && m_socket.isOpen()) {
    sendMessage("HEARTBEAT", {});
  }
}

void ClassClient::processMessage(const QByteArray &data) {
  QJsonParseError parseError;
  QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
  
  if (parseError.error != QJsonParseError::NoError) {
    return;
  }

  if (!doc.isObject()) {
    return;
  }

  QJsonObject obj = doc.object();
  QString type = obj["type"].toString();
  QJsonObject responseData = obj["data"].toObject();

  if (type == "AUTH_RESPONSE") {
    bool success = responseData["success"].toBool();
    if (success) {
      m_clientId = responseData["clientId"].toString();
      m_state = ClientState::CS4_CONNECTED;
      emit stateChanged(static_cast<int>(m_state));
      emit connectionEstablished(m_clientId);
      m_heartbeatTimer.start(kHeartbeatInterval);
    } else {
      QString reason = responseData["reason"].toString();
      m_state = ClientState::CS5_ERROR;
      emit stateChanged(static_cast<int>(m_state));
      emit connectionFailed(reason);
      m_socket.close();
    }
  } else if (type == "HEARTBEAT") {
  } else if (type == "DISCONNECT") {
    disconnectFromServer();
  } else if (type == "ERROR") {
    QString reason = responseData["reason"].toString();
    emit connectionFailed(reason);
  }
}

void ClassClient::sendMessage(const QString &type, const QJsonObject &data) {
  if (!m_socket.isOpen()) {
    return;
  }

  QJsonObject message;
  message["type"] = type;
  message["timestamp"] = QDateTime::currentMSecsSinceEpoch();
  message["data"] = data;

  QJsonDocument doc(message);
  m_socket.write(doc.toJson(QJsonDocument::Compact));
  m_socket.flush();
}

void ClassClient::authenticate() {
  QJsonObject authData;
  authData["password"] = m_password;
  authData["studentId"] = m_identity.studentId;
  authData["studentName"] = m_identity.studentName;
  authData["classCode"] = m_identity.classCode;

  sendMessage("AUTH_REQUEST", authData);
}

} // namespace student