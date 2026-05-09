#pragma once

#include <QObject>
#include <QJsonObject>
#include <QTcpSocket>
#include <QTimer>
#include <memory>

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

  // Hand-raise API
  void setHandRaised(bool raised);
  bool isHandRaised() const;

signals:
  void stateChanged(int state);
  void authSuccess(const QString &sessionToken);
  void authFailed(const QString &reason);
  void signInSuccess(const QString &clientId, const QString &className);
  void signInFailed(const QString &reason);
  void disconnected();
  void heartbeatTimeout();
  void handStateChanged(bool raised);
  void chatMessageReceived(const QString &from, const QString &message);

private slots:
  void onConnected();
  void onReadyRead();
  void onDisconnected();
  void onError(QAbstractSocket::SocketError error);
  void onHeartbeatTimer();
  void onConnectTimeout();

private:
  void processMessage(const QByteArray &data);
  void sendMessage(const QString &type, const QJsonObject &data);
  void sendAuthRequest();

  QTcpSocket m_socket;
  QByteArray m_readBuffer;
  QTimer m_heartbeatTimer;
  QTimer m_connectTimeoutTimer;
  
  QString m_host;
  int m_port = 0;
  QString m_password;
  QString m_sessionToken;
  StudentIdentity m_identity;
  QString m_clientId;
  QString m_className;
  
  ClientState m_state = ClientState::CS0_DISCONNECTED;
  
  static constexpr int kHeartbeatInterval = 10000;   // 10 seconds
  static constexpr int kHeartbeatTimeout = 30000;    // 30 seconds
  static constexpr int kConnectTimeout = 15000;      // 15 seconds
  bool m_handRaised = false;
};

} // namespace student
