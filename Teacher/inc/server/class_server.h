#pragma once

#include <QObject>
#include <QTcpServer>
#include <QSslSocket>
#include <QSslCertificate>
#include <QSslKey>
#include <QTimer>
#include <QMap>
#include <memory>

class ClassServer : public QObject {
  Q_OBJECT

public:
  enum class ServerState {
    SS0_STOPPED,
    SS1_STARTING,
    SS2_WAITING,
    SS3_AUTHENTICATING,
    SS4_CONNECTED,
    SS5_ERROR
  };

  explicit ClassServer(QObject *parent = nullptr);
  ~ClassServer() override;

  bool startServer(int port, const QString &password, const QString &groupName);
  void stopServer();
  ServerState getState() const;
  QString getStateString() const;

signals:
  void stateChanged(ServerState state);
  void clientConnected(const QString &clientId);
  void clientDisconnected(const QString &clientId);
  void authenticationFailed(const QString &clientId, const QString &reason);
  void heartbeatTimeout(const QString &clientId);

private slots:
  void onNewConnection();
  void onSslErrors(const QList<QSslError> &errors);
  void onReadyRead();
  void onDisconnected();
  void onHeartbeatTimer();

private:
  bool loadSslCertificate();
  bool generateSelfSignedCertificate();
  void processMessage(QSslSocket *socket, const QByteArray &data);
  void sendResponse(QSslSocket *socket, const QString &type, const QJsonObject &data);
  void authenticateClient(QSslSocket *socket, const QJsonObject &authData);

  QTcpServer m_server;
  QSslCertificate m_certificate;
  QSslKey m_privateKey;
  QString m_password;
  QString m_groupName;
  ServerState m_state = ServerState::SS0_STOPPED;

  struct ClientInfo {
    QSslSocket *socket = nullptr;
    QString clientId;
    QString studentId;
    QString studentName;
    QString classCode;
    qint64 lastHeartbeat = 0;
    bool authenticated = false;
  };
  QMap<QSslSocket*, ClientInfo> m_clients;

  QTimer m_heartbeatTimer;
  static constexpr int kHeartbeatInterval = 10000;  // 10 seconds
  static constexpr int kHeartbeatTimeout = 30000;   // 30 seconds
};
