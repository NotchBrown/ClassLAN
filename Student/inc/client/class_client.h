#pragma once

#include <QObject>
#include <QJsonObject>
#include <QList>
#include <QPair>
#include <QSslSocket>
#include <QTimer>
#include <memory>
#include <QSslCertificate>

#include "main.h"

namespace student {

class ClassClient : public QObject {
  Q_OBJECT

public:
  enum class ClientState {
    CS0_DISCONNECTED,
    CS1_CONNECTING,
    CS2_CONNECTED,
    CS3_AUTHENTICATING,
    CS4_AUTHENTICATED,
    CS5_SIGNING_IN,
    CS6_CONNECTED,
    CS7_ERROR
  };

  explicit ClassClient(QObject *parent = nullptr);
  ~ClassClient() override;

  bool connectToServer(const QString &host, int port, const QString &password);
  bool signIn(const StudentIdentity &identity);
  void disconnectFromServer();
  void sendChatMessage(const QString &message);
  ClientState getState() const;
  QString getStateString() const;
  QString getConnectedClientId() const;
  QString getClassName() const;

  // Chat buffer: messages received while UI is closed
  QList<QPair<QString, QString>> takeChatBuffer();

  // Hand-raise API
  void setHandRaised(bool raised);
  bool isHandRaised() const;

  // SSL configuration
  void setCaCertificate(const QSslCertificate &cert);
  void setCaCertificatePath(const QString &path);
  void setVerifySsl(bool verify);

signals:
  void stateChanged(int state);
  void authSuccess(const QString &sessionToken);
  void authFailed(const QString &reason);
  void signInSuccess(const QString &clientId, const QString &className, const QString &studentName);
  void signInFailed(const QString &reason);
  void disconnected();
  // Emitted when the server explicitly sends a DISCONNECT frame with a reason
  void serverInitiatedDisconnect(const QString &reason);
  void heartbeatTimeout();
  void handStateChanged(bool raised);
  void chatMessageReceived(const QString &from, const QString &message);
  void sslErrors(const QList<QSslError> &errors);
  void broadcastStarted(const QJsonObject &data);
  void broadcastStopped();

private slots:
  void onConnected();
  void onReadyRead();
  void onDisconnected();
  void onError(QAbstractSocket::SocketError error);
  void onHeartbeatTimer();
  void onConnectTimeout();
  void onReconnectTimer();
  void onSslErrors(const QList<QSslError> &errors);
  void onScreenCaptureTimer();

private:
  void processMessage(const QByteArray &data);
  void sendMessage(const QString &type, const QJsonObject &data);
  void sendAuthRequest();
  void configureSsl();
  void captureAndSendScreen();

  QSslSocket m_socket;
  QByteArray m_readBuffer;
  QTimer m_heartbeatTimer;
  QTimer m_connectTimeoutTimer;
  QTimer m_reconnectTimer;
  QTimer m_screenCaptureTimer;
  
  QString m_host;
  int m_port = 0;
  QString m_password;
  QString m_sessionToken;
  StudentIdentity m_identity;
  QString m_clientId;
  QString m_className;
  QString m_studentName;
  
  ClientState m_state = ClientState::CS0_DISCONNECTED;
  
  static constexpr int kHeartbeatInterval = 10000;   // 10 seconds
  static constexpr int kHeartbeatTimeout = 30000;    // 30 seconds
  static constexpr int kConnectTimeout = 15000;      // 15 seconds
  static constexpr int kReconnectBaseMs = 1000;      // 1 second
  static constexpr int kMaxReconnectAttempts = 6;
  int m_reconnectAttempts = 0;
  bool m_userInitiatedDisconnect = false;
  bool m_handRaised = false;
  QList<QPair<QString, QString>> m_chatBuffer;
  
  // Screen capture
  ScreenConfig m_screenConfig;
  
  // SSL configuration
  QSslCertificate m_caCertificate;
  QString m_caCertificatePath;
  bool m_verifySsl = true;
};

} // namespace student
