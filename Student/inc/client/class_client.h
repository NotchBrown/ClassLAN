#pragma once

#include <QObject>
#include <QSslSocket>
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
    CS2_SSL_HANDSHAKE,
    CS3_AUTHENTICATING,
    CS4_CONNECTED,
    CS5_ERROR
  };

  explicit ClassClient(QObject *parent = nullptr);
  ~ClassClient() override;

  bool connectToServer(const QString &host, int port, const QString &password, const StudentIdentity &identity);
  void disconnectFromServer();
  ClientState getState() const;
  QString getStateString() const;
  QString getConnectedClientId() const;

signals:
  void stateChanged(int state);
  void connectionEstablished(const QString &clientId);
  void connectionFailed(const QString &reason);
  void disconnected();
  void heartbeatTimeout();

private slots:
  void onConnected();
  void onSslErrors(const QList<QSslError> &errors);
  void onEncrypted();
  void onReadyRead();
  void onDisconnected();
  void onError(QAbstractSocket::SocketError error);
  void onHeartbeatTimer();
  void sendHeartbeat();

private:
  void processMessage(const QByteArray &data);
  void sendMessage(const QString &type, const QJsonObject &data);
  void authenticate();

  QSslSocket m_socket;
  QTimer m_heartbeatTimer;
  QTimer m_connectTimeoutTimer;
  
  QString m_host;
  int m_port = 0;
  QString m_password;
  StudentIdentity m_identity;
  QString m_clientId;
  
  ClientState m_state = ClientState::CS0_DISCONNECTED;
  
  static constexpr int kHeartbeatInterval = 10000;   // 10 seconds
  static constexpr int kHeartbeatTimeout = 30000;    // 30 seconds
  static constexpr int kConnectTimeout = 15000;      // 15 seconds
};

} // namespace student