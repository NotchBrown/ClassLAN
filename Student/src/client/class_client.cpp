#include "client/class_client.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDateTime>
#include <QDebug>

namespace student {

ClassClient::ClassClient(QObject *parent) : QObject(parent) {
  connect(&m_socket, &QTcpSocket::connected, this, &ClassClient::onConnected);
  connect(&m_socket, &QTcpSocket::readyRead, this, &ClassClient::onReadyRead);
  connect(&m_socket, &QTcpSocket::disconnected, this, &ClassClient::onDisconnected);
  connect(&m_socket, &QTcpSocket::errorOccurred, this, &ClassClient::onError);
  connect(&m_heartbeatTimer, &QTimer::timeout, this, &ClassClient::onHeartbeatTimer);
  connect(&m_connectTimeoutTimer, &QTimer::timeout, this, &ClassClient::onConnectTimeout);
  connect(&m_reconnectTimer, &QTimer::timeout, this, &ClassClient::onReconnectTimer);
  m_reconnectTimer.setSingleShot(true);
}

ClassClient::~ClassClient() {
  disconnectFromServer();
}

bool ClassClient::connectToServer(const QString &host, int port, const QString &password) {
  // Prevent starting a connection if we are already actively connecting/connected
  if (m_state == ClientState::CS1_CONNECTING || m_state == ClientState::CS2_CONNECTED ||
      m_state == ClientState::CS3_AUTHENTICATING || m_state == ClientState::CS5_SIGNING_IN ||
      m_state == ClientState::CS6_CONNECTED) {
    return false;
  }

  // Prepare for a fresh connect attempt
  m_userInitiatedDisconnect = false;
  m_reconnectTimer.stop();
  m_reconnectAttempts = 0;

  m_host = host;
  m_port = port;
  m_password = password;
  m_sessionToken.clear();
  m_clientId.clear();
  m_className.clear();
  m_readBuffer.clear();

  // Ensure socket is in a clean state
  m_heartbeatTimer.stop();
  m_connectTimeoutTimer.stop();
  m_socket.abort();

  m_state = ClientState::CS1_CONNECTING;
  emit stateChanged(static_cast<int>(m_state));

  m_connectTimeoutTimer.start(kConnectTimeout);
  m_socket.connectToHost(host, port);

  STUDENT_DEBUG << "Connecting to server" << host << ":" << port;
  return true;
}

bool ClassClient::signIn(const StudentIdentity &identity) {
  if (m_state != ClientState::CS4_AUTHENTICATED) {
    return false;
  }

  m_identity = identity;
  m_state = ClientState::CS5_SIGNING_IN;
  emit stateChanged(static_cast<int>(m_state));

  QJsonObject signInData;
  signInData["sessionToken"] = m_sessionToken;
  signInData["classCode"] = identity.classCode;
  signInData["studentId"] = identity.studentId;
  signInData["studentName"] = identity.studentName;
  signInData["password"] = identity.password;
  // Include explicit grade/class fields to match server-side expectations
  signInData["grade"] = identity.grade;
  signInData["class"] = identity.cls;

  sendMessage("SIGN_IN_REQUEST", signInData);
  
  STUDENT_DEBUG << "Signing in as" << identity.studentName << "(" << identity.studentId << ")";
  return true;
}

void ClassClient::disconnectFromServer() {
  if (m_state != ClientState::CS0_DISCONNECTED) {
    m_userInitiatedDisconnect = true;
    m_reconnectTimer.stop();
    m_reconnectAttempts = 0;
    sendMessage("DISCONNECT", {});
    m_socket.close();
    m_heartbeatTimer.stop();
    m_state = ClientState::CS0_DISCONNECTED;
    emit stateChanged(static_cast<int>(m_state));
    STUDENT_DEBUG << "Disconnected from server (user requested)";
  }
}

ClassClient::ClientState ClassClient::getState() const {
  return m_state;
}

QString ClassClient::getStateString() const {
  switch (m_state) {
    case ClientState::CS0_DISCONNECTED: return "Disconnected";
    case ClientState::CS1_CONNECTING: return "Connecting";
    case ClientState::CS2_CONNECTED: return "Connected";
    case ClientState::CS3_AUTHENTICATING: return "Authenticating";
    case ClientState::CS4_AUTHENTICATED: return "Authenticated";
    case ClientState::CS5_SIGNING_IN: return "Signing in";
    case ClientState::CS6_CONNECTED: return "Connected";
    case ClientState::CS7_ERROR: return "Error";
    default: return "Unknown";
  }
}

QString ClassClient::getConnectedClientId() const {
  return m_clientId;
}

QString ClassClient::getClassName() const {
  return m_className;
}

void ClassClient::onConnected() {
  m_connectTimeoutTimer.stop();
  // Reset reconnect attempts on successful connect
  m_reconnectAttempts = 0;
  m_reconnectTimer.stop();

  m_state = ClientState::CS2_CONNECTED;
  emit stateChanged(static_cast<int>(m_state));

  qDebug() << "Connected to server, sending auth request";
  sendAuthRequest();
}

void ClassClient::onReadyRead() {
  m_readBuffer.append(m_socket.readAll());

  while (true) {
    int newlineIndex = m_readBuffer.indexOf('\n');
    if (newlineIndex < 0) {
      break;
    }

    QByteArray frame = m_readBuffer.left(newlineIndex).trimmed();
    m_readBuffer.remove(0, newlineIndex + 1);

    if (!frame.isEmpty()) {
      processMessage(frame);
    }
  }
}

void ClassClient::onDisconnected() {
  m_heartbeatTimer.stop();
  if (m_state != ClientState::CS0_DISCONNECTED) {
    m_state = ClientState::CS0_DISCONNECTED;
    emit stateChanged(static_cast<int>(m_state));
    emit disconnected();
    qDebug() << "Disconnected from server";

    // If disconnect was not requested by user, attempt automatic reconnect with backoff
    if (!m_userInitiatedDisconnect) {
      if (m_reconnectAttempts < kMaxReconnectAttempts) {
        int delay = kReconnectBaseMs * (1 << m_reconnectAttempts);
        if (delay > 30000) delay = 30000; // cap delay at 30s
        m_reconnectTimer.start(delay);
        STUDENT_DEBUG << "Scheduling reconnect in ms:" << delay << "attempt" << m_reconnectAttempts + 1;
        ++m_reconnectAttempts;
      } else {
        STUDENT_DEBUG << "Max reconnect attempts reached";
        // Leave in error state so UI can recover
        m_state = ClientState::CS7_ERROR;
        emit stateChanged(static_cast<int>(m_state));
      }
    } else {
      // Clear user-initiated flag after handling
      m_userInitiatedDisconnect = false;
    }
  }
}

void ClassClient::onError(QAbstractSocket::SocketError error) {
  m_connectTimeoutTimer.stop();
  QString err = m_socket.errorString();
  qWarning() << "Socket error:" << err;

  // Ensure socket is aborted to allow a clean reconnect attempt
  m_socket.abort();

  // Preserve previous state to determine which failure signal to emit
  ClientState prev = m_state;
  m_state = ClientState::CS7_ERROR;
  emit stateChanged(static_cast<int>(m_state));

  if (prev == ClientState::CS1_CONNECTING || prev == ClientState::CS2_CONNECTED || prev == ClientState::CS3_AUTHENTICATING) {
    emit authFailed(err);
  } else if (prev == ClientState::CS5_SIGNING_IN) {
    emit signInFailed(err);
  } else {
    // Generic disconnect for other states
    emit disconnected();
  }

  // If error wasn't caused by an explicit user disconnect, schedule reconnect
  if (!m_userInitiatedDisconnect) {
    if (m_reconnectAttempts < kMaxReconnectAttempts) {
      int delay = kReconnectBaseMs * (1 << m_reconnectAttempts);
      if (delay > 30000) delay = 30000;
      m_reconnectTimer.start(delay);
      STUDENT_DEBUG << "Scheduling reconnect (after error) in ms:" << delay;
      ++m_reconnectAttempts;
    } else {
      STUDENT_DEBUG << "Max reconnect attempts reached (error path)";
    }
  }
}

void ClassClient::onReconnectTimer() {
  STUDENT_DEBUG << "Reconnect timer fired, attempting to reconnect";
  // Attempt reconnect using last-known host/port/password
  if (!m_host.isEmpty() && m_port > 0) {
    connectToServer(m_host, m_port, m_password);
  }
}

void ClassClient::onHeartbeatTimer() {
  QJsonObject hb;
  hb["handRaised"] = m_handRaised;
  sendMessage("HEARTBEAT", hb);
}

void ClassClient::setHandRaised(bool raised) {
  if (m_handRaised == raised) return;
  m_handRaised = raised;
  emit handStateChanged(m_handRaised);
  // Send an immediate heartbeat so the teacher sees the change promptly
  QJsonObject hb;
  hb["handRaised"] = m_handRaised;
  sendMessage("HEARTBEAT", hb);
}

bool ClassClient::isHandRaised() const { return m_handRaised; }

void ClassClient::onConnectTimeout() {
  m_socket.abort();
  m_state = ClientState::CS7_ERROR;
  emit stateChanged(static_cast<int>(m_state));
  emit authFailed("Connection timeout");
  qWarning() << "Connection timeout";
}

void ClassClient::processMessage(const QByteArray &data) {
  QJsonParseError parseError;
  QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
  
  if (parseError.error != QJsonParseError::NoError) {
    qWarning() << "Invalid JSON received:" << parseError.errorString();
    return;
  }

  if (!doc.isObject()) {
    return;
  }

  QJsonObject obj = doc.object();
  QString type = obj["type"].toString();
  QJsonObject dataObj = obj["data"].toObject();
  
  STUDENT_DEBUG << "Received message type:" << type;
  
  if (type == "AUTH_RESPONSE") {
    bool success = dataObj["success"].toBool(false);
    if (success) {
      m_sessionToken = dataObj["sessionToken"].toString();
      m_state = ClientState::CS4_AUTHENTICATED;
      emit stateChanged(static_cast<int>(m_state));
      emit authSuccess(m_sessionToken);
      STUDENT_DEBUG << "Auth success, session token:" << m_sessionToken;
    } else {
      QString reason = dataObj["reason"].toString("Unknown error");
      m_state = ClientState::CS7_ERROR;
      emit stateChanged(static_cast<int>(m_state));
      emit authFailed(reason);
      qWarning() << "Auth failed:" << reason;
    }
  } else if (type == "SIGN_IN_RESPONSE") {
    bool success = dataObj["success"].toBool(false);
    if (success) {
      m_clientId = dataObj["clientId"].toString();
      m_className = dataObj["className"].toString();
      m_state = ClientState::CS6_CONNECTED;
      emit stateChanged(static_cast<int>(m_state));
      emit signInSuccess(m_clientId, m_className);
      m_heartbeatTimer.start(kHeartbeatInterval);
      STUDENT_DEBUG << "Sign in success, clientId:" << m_clientId;
    } else {
      QString reason = dataObj["reason"].toString("Unknown error");
      // Sign-in failed due to application-level reason (e.g., class not found or bad credentials).
      // Keep authentication state so user can retry signing in without re-authenticating.
      m_state = ClientState::CS4_AUTHENTICATED;
      emit stateChanged(static_cast<int>(m_state));
      emit signInFailed(reason);
      qWarning() << "Sign in failed:" << reason;
    }
  } else if (type == "HEARTBEAT") {
    // Do nothing, just acknowledge
  } else if (type == "CHAT") {
    QString from = dataObj["from"].toString();
    QString msg = dataObj["message"].toString();
    // Store in buffer so UI can retrieve history when opened
    m_chatBuffer.append(qMakePair(from, msg));
    emit chatMessageReceived(from, msg);
  } else if (type == "DISCONNECT") {
    QString reason = dataObj["reason"].toString();
    STUDENT_DEBUG << "Server requested disconnect:" << reason;
    // Mark as server-initiated so client will attempt reconnect
    m_userInitiatedDisconnect = false;
    m_heartbeatTimer.stop();
    m_state = ClientState::CS0_DISCONNECTED;
    emit stateChanged(static_cast<int>(m_state));
    emit serverInitiatedDisconnect(reason);
    // Close the socket to ensure onDisconnected path runs
    if (m_socket.state() == QAbstractSocket::ConnectedState) {
      m_socket.close();
    }
  } else if (type == "ERROR") {
    QString reason = dataObj["reason"].toString("Unknown error");
    qWarning() << "Server error:" << reason;
  } else if (type == "SET_HAND") {
    // Teacher instructs client to set hand state
    bool hand = dataObj["handRaised"].toBool(false);
    setHandRaised(hand);
  }
}

QList<QPair<QString, QString>> ClassClient::takeChatBuffer() {
  QList<QPair<QString, QString>> copy = m_chatBuffer;
  m_chatBuffer.clear();
  return copy;
}

void ClassClient::sendChatMessage(const QString &message) {
  QJsonObject data;
  data["room"] = "public";
  data["message"] = message;
  sendMessage("CHAT", data);
}

void ClassClient::sendMessage(const QString &type, const QJsonObject &data) {
  if (m_socket.state() != QAbstractSocket::ConnectedState) {
    return;
  }

  QJsonObject msg;
  msg["type"] = type;
  msg["timestamp"] = QDateTime::currentMSecsSinceEpoch();
  msg["data"] = data;

  QJsonDocument doc(msg);
  QByteArray payload = doc.toJson(QJsonDocument::Compact);
  payload.append('\n');
  m_socket.write(payload);
  m_socket.flush();
}

void ClassClient::sendAuthRequest() {
  m_state = ClientState::CS3_AUTHENTICATING;
  emit stateChanged(static_cast<int>(m_state));

  QJsonObject authData;
  authData["password"] = m_password;
  sendMessage("AUTH_REQUEST", authData);
}

} // namespace student
