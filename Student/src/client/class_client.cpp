#include "client/class_client.h"
#include "main.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QStandardPaths>
#include <QSettings>
#include <QSslConfiguration>
#include <QDir>
#include <QFileInfo>
#include <QScreen>
#include <QGuiApplication>
#include <QImage>
#include <QBuffer>

namespace student {

ClassClient::ClassClient(QObject *parent) : QObject(parent) {
  connect(&m_socket, &QSslSocket::connected, this, &ClassClient::onConnected);
  connect(&m_socket, &QSslSocket::readyRead, this, &ClassClient::onReadyRead);
  connect(&m_socket, &QSslSocket::disconnected, this, &ClassClient::onDisconnected);
  connect(&m_socket, &QSslSocket::errorOccurred, this, &ClassClient::onError);
  connect(&m_socket, &QSslSocket::sslErrors, this, &ClassClient::onSslErrors);
  // Log when TLS handshake completes
  connect(&m_socket, &QSslSocket::encrypted, this, [this]() {
    qDebug() << "[STUDENT DEBUG] TLS handshake completed with" << m_host << ":" << m_port;
    // Verify peer certificate fingerprint if we have a stored one for the default cert
    QSslCertificate peer = m_socket.peerCertificate();
    if (!peer.isNull()) {
      QByteArray peerFp = peer.digest(QCryptographicHash::Sha256).toHex();
      qDebug() << "[STUDENT DEBUG] Peer certificate fingerprint:" << QString::fromUtf8(peerFp);
      QSettings settings("ClassLAN", "Student");
      QString defaultCert = settings.value("Certificate/default", QString()).toString();
      qDebug() << "[STUDENT DEBUG] Default cert from settings:" << defaultCert;
      if (!defaultCert.isEmpty()) {
        QString storedFp = settings.value(QString("Certificate/fingerprint_%1").arg(defaultCert)).toString();
        qDebug() << "[STUDENT DEBUG] Stored fingerprint:" << storedFp;
        if (!storedFp.isEmpty()) {
          if (QString::fromUtf8(peerFp) != storedFp) {
            qDebug() << "[STUDENT DEBUG] Peer fingerprint mismatch after handshake; aborting connection";
            m_socket.abort();
            return;
          }
          qDebug() << "[STUDENT DEBUG] Peer fingerprint matches stored fingerprint";
        }
      }
    } else {
      qDebug() << "[STUDENT DEBUG] No peer certificate received!";
    }
    
    // Now that TLS handshake is complete, send authentication request
    qDebug() << "[STUDENT DEBUG] Sending auth request after TLS handshake";
    sendAuthRequest();
  });
  connect(&m_heartbeatTimer, &QTimer::timeout, this, &ClassClient::onHeartbeatTimer);
  connect(&m_connectTimeoutTimer, &QTimer::timeout, this, &ClassClient::onConnectTimeout);
  connect(&m_reconnectTimer, &QTimer::timeout, this, &ClassClient::onReconnectTimer);
  connect(&m_screenCaptureTimer, &QTimer::timeout, this, &ClassClient::onScreenCaptureTimer);
  m_reconnectTimer.setSingleShot(true);
}

ClassClient::~ClassClient() {
  disconnectFromServer();
}

bool ClassClient::connectToServer(const QString &host, int port, const QString &password) {
  qDebug() << "[STUDENT DEBUG] connectToServer called:" << host << ":" << port;
  
  // Prevent starting a connection if we are already actively connecting/connected
  if (m_state == ClientState::CS1_CONNECTING || m_state == ClientState::CS2_CONNECTED ||
      m_state == ClientState::CS3_AUTHENTICATING || m_state == ClientState::CS5_SIGNING_IN ||
      m_state == ClientState::CS6_CONNECTED) {
    qDebug() << "[STUDENT DEBUG] Already connecting/connected, returning false";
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
  m_studentName.clear();
  m_readBuffer.clear();

  // Ensure socket is in a clean state
  m_heartbeatTimer.stop();
  m_connectTimeoutTimer.stop();
  m_socket.abort();

  // Configure SSL before connecting
  qDebug() << "[STUDENT DEBUG] Configuring SSL...";
  configureSsl();

  m_state = ClientState::CS1_CONNECTING;
  emit stateChanged(static_cast<int>(m_state));

  m_connectTimeoutTimer.start(kConnectTimeout);
  m_socket.connectToHostEncrypted(host, port);

  qDebug() << "[STUDENT DEBUG] Calling connectToHostEncrypted:" << host << ":" << port;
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

  qDebug() << "[STUDENT DEBUG] TCP connection established, waiting for TLS handshake";
  qDebug() << "[STUDENT DEBUG] Socket state:" << m_socket.state();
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
  m_screenCaptureTimer.stop();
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
  qDebug() << "[STUDENT DEBUG] Socket error occurred!";
  qDebug() << "[STUDENT DEBUG] Error code:" << error;
  qDebug() << "[STUDENT DEBUG] Error string:" << err;
  qDebug() << "[STUDENT DEBUG] Socket state:" << m_socket.state();
  qDebug() << "[STUDENT DEBUG] Last known host:" << m_host << ":" << m_port;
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
      m_studentName = dataObj["studentName"].toString();
      m_state = ClientState::CS6_CONNECTED;
      emit stateChanged(static_cast<int>(m_state));
      emit signInSuccess(m_clientId, m_className, m_studentName);
      m_heartbeatTimer.start(kHeartbeatInterval);
      STUDENT_DEBUG << "Sign in success, clientId:" << m_clientId << ", studentName:" << m_studentName;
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
  } else if (type == "CHAT_MESSAGE") {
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
  } else if (type == "SCREEN_CONFIG") {
    // Server sends screen capture configuration
    int interval = dataObj["interval"].toInt(60000);
    int quality = dataObj["quality"].toInt(70);
    
    // Allow fast refresh down to 1 second when screen view is active
    m_screenConfig.intervalMs = qBound(1000, interval, 300000);
    m_screenConfig.jpgQuality = qBound(0, quality, 100);
    
    // (Re)start screen capture timer
    if (m_screenConfig.intervalMs > 0) {
      m_screenCaptureTimer.stop();
      m_screenCaptureTimer.start(m_screenConfig.intervalMs);
      STUDENT_DEBUG << "Screen capture timer started with interval" << m_screenConfig.intervalMs << "ms, quality" << m_screenConfig.jpgQuality;
    } else {
      m_screenCaptureTimer.stop();
    }
  } else if (type == "SCREEN_CAPTURE_REQUEST") {
    // Server requests immediate screen capture
    captureAndSendScreen();
  } else if (type == "VNC_BROADCAST_START") {
    // Teacher starts screen broadcast
    emit broadcastStarted(dataObj);
  } else if (type == "VNC_BROADCAST_STOP") {
    // Teacher stops screen broadcast
    emit broadcastStopped();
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
  data["from"] = m_studentName.isEmpty() ? m_clientId : m_studentName;
  sendMessage("CHAT_MESSAGE", data);
}

void ClassClient::setCaCertificate(const QSslCertificate &cert) {
  m_caCertificate = cert;
}

void ClassClient::setCaCertificatePath(const QString &path) {
  m_caCertificatePath = path;
}

void ClassClient::setVerifySsl(bool verify) {
  m_verifySsl = verify;
}

void ClassClient::configureSsl() {
  QSslConfiguration sslConfig = QSslConfiguration::defaultConfiguration();
  
  // If no default certificate chosen, and there is exactly one cert in the
  // cert folder, auto-set it as default and save its fingerprint.
  {
    QSettings settingsAuto("ClassLAN", "Student");
    if (!settingsAuto.contains("Certificate/default")) {
      QDir certDir(student::appDataStudentDirPath() + "/cert");
      if (certDir.exists()) {
        QStringList certFiles = certDir.entryList(QStringList{"*.crt"}, QDir::Files);
        if (certFiles.size() == 1) {
          QString certFileName = certFiles.first();
          QString certPath = certDir.filePath(certFileName);
          QFile cf(certPath);
          if (cf.open(QIODevice::ReadOnly)) {
            QByteArray data = cf.readAll();
            cf.close();
            QSslCertificate c(data, QSsl::Pem);
            if (!c.isNull()) {
              QString name = QFileInfo(certFileName).baseName();
              settingsAuto.setValue("Certificate/default", name);
              settingsAuto.setValue(QString("Certificate/fingerprint_%1").arg(name),
                                    QString::fromUtf8(c.digest(QCryptographicHash::Sha256).toHex()));
              STUDENT_DEBUG << "Auto-set default certificate to" << name;
            }
          }
        }
      }
    }
  }

  // Load CA certificate if specified
  if (!m_caCertificatePath.isEmpty() && QFile::exists(m_caCertificatePath)) {
    QFile certFile(m_caCertificatePath);
    if (certFile.open(QIODevice::ReadOnly)) {
      QSslCertificate cert(&certFile, QSsl::Pem);
      if (!cert.isNull()) {
        QList<QSslCertificate> caCerts = sslConfig.caCertificates();
        caCerts.append(cert);
        sslConfig.setCaCertificates(caCerts);
        STUDENT_DEBUG << "Loaded CA certificate from:" << m_caCertificatePath;
      }
      certFile.close();
    }
  }
  
  // If no explicit CA cert configured, try to load default from settings
  if (m_caCertificatePath.isEmpty()) {
    QSettings settings("ClassLAN", "Student");
    QString defaultCert = settings.value("Certificate/default", "default").toString();
    QString defaultCaPath = student::appDataStudentDirPath() + "/cert/" + defaultCert + ".crt";
    
    if (QFile::exists(defaultCaPath)) {
      QFile certFile(defaultCaPath);
      if (certFile.open(QIODevice::ReadOnly)) {
        QSslCertificate cert(&certFile, QSsl::Pem);
        if (!cert.isNull()) {
          QList<QSslCertificate> caCerts = sslConfig.caCertificates();
          caCerts.append(cert);
          sslConfig.setCaCertificates(caCerts);
          STUDENT_DEBUG << "Loaded default CA certificate from:" << defaultCaPath;
        }
        certFile.close();
      }
    }
  }
  
  // Set verification mode
  if (m_verifySsl) {
    sslConfig.setPeerVerifyMode(QSslSocket::VerifyPeer);
  } else {
    sslConfig.setPeerVerifyMode(QSslSocket::VerifyNone);
    STUDENT_DEBUG << "SSL verification disabled";
  }
  
  sslConfig.setProtocol(QSsl::TlsV1_2OrLater);
  m_socket.setSslConfiguration(sslConfig);
}

void ClassClient::onSslErrors(const QList<QSslError> &errors) {
  STUDENT_DEBUG << "SSL errors occurred:";
  for (const QSslError &error : errors) {
    STUDENT_DEBUG << "  -" << error.errorString();
  }

  // First, attempt fingerprint pinning: if we have a stored fingerprint for the
  // default certificate, accept the connection only if the peer's fingerprint matches.
  QSettings settings("ClassLAN", "Student");
  QString defaultCert = settings.value("Certificate/default", QString()).toString();
  QString storedFp;
  if (!defaultCert.isEmpty()) {
    storedFp = settings.value(QString("Certificate/fingerprint_%1").arg(defaultCert)).toString();
  }

  if (!storedFp.isEmpty()) {
    QSslCertificate peer = m_socket.peerCertificate();
    if (peer.isNull()) {
      STUDENT_DEBUG << "No peer certificate available; aborting";
      m_socket.abort();
      return;
    }
    QString peerFp = QString::fromUtf8(peer.digest(QCryptographicHash::Sha256).toHex());
    if (peerFp == storedFp) {
      STUDENT_DEBUG << "Peer fingerprint matches stored fingerprint; ignoring SSL errors";
      m_socket.ignoreSslErrors();
      return;
    }
    STUDENT_DEBUG << "Peer fingerprint mismatch; aborting connection";
    m_socket.abort();
    return;
  }

  emit sslErrors(errors);

  // If verification is disabled globally, ignore SSL errors (fallback for debug/testing)
  if (!m_verifySsl) {
    m_socket.ignoreSslErrors();
  }
}

void ClassClient::sendMessage(const QString &type, const QJsonObject &data) {
  // For SSL connections, we need both ConnectedState AND isEncrypted()
  if (m_socket.state() != QAbstractSocket::ConnectedState || !m_socket.isEncrypted()) {
    qDebug() << "[STUDENT DEBUG] Cannot send message - Socket state:" << m_socket.state() 
             << ", Encrypted:" << m_socket.isEncrypted();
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

  qDebug() << "[STUDENT DEBUG] Sending AUTH_REQUEST, password length:" << m_password.length();
  qDebug() << "[STUDENT DEBUG] Socket state before send:" << m_socket.state();

  QJsonObject authData;
  authData["password"] = m_password;
  sendMessage("AUTH_REQUEST", authData);
  
  qDebug() << "[STUDENT DEBUG] AUTH_REQUEST sent successfully";
}

void ClassClient::onScreenCaptureTimer() {
  captureAndSendScreen();
}

void ClassClient::captureAndSendScreen() {
  // Verify we're still connected and encrypted
  if (m_socket.state() != QAbstractSocket::ConnectedState || !m_socket.isEncrypted()) {
    STUDENT_DEBUG << "Cannot capture screen: not connected/encrypted";
    return;
  }
  
  // Get primary screen
  QScreen *screen = QGuiApplication::primaryScreen();
  if (!screen) {
    STUDENT_DEBUG << "Failed to get primary screen";
    return;
  }
  
  // Grab full screen
  QPixmap pixmap = screen->grabWindow(0);
  if (pixmap.isNull()) {
    STUDENT_DEBUG << "Failed to grab screen";
    return;
  }
  
  // Convert to QImage for JPEG compression
  QImage image = pixmap.toImage();
  int originalWidth = image.width();
  int originalHeight = image.height();
  
  // Compress to JPEG with configured quality
  QByteArray jpegBuffer;
  QBuffer buffer(&jpegBuffer);
  buffer.open(QIODevice::WriteOnly);
  
  if (!image.save(&buffer, "JPEG", m_screenConfig.jpgQuality)) {
    STUDENT_DEBUG << "Failed to encode JPEG image";
    return;
  }
  buffer.close();
  
  // Encode to Base64
  QString imageBase64 = QString::fromLatin1(jpegBuffer.toBase64());
  
  // Build SCREEN_CAPTURE message
  QJsonObject data;
  data["image"] = imageBase64;
  data["width"] = originalWidth;
  data["height"] = originalHeight;
  data["clientId"] = m_clientId;
  
  sendMessage("SCREEN_CAPTURE", data);
  
  STUDENT_DEBUG << "Screen capture sent:" << originalWidth << "x" << originalHeight
                << "(" << jpegBuffer.size() << "bytes after compression)";
}

} // namespace student
