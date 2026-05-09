#pragma once

#include <QObject>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QMap>
#include <QSet>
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
  bool sendCommandToClient(const QString &clientIdOrStudentId, const QString &type, const QJsonObject &data);
  bool disconnectClient(const QString &clientIdOrStudentId, const QString &reason = QString());
  bool ignoreStudent(const QString &clientIdOrStudentId);
  bool unignoreStudent(const QString &clientIdOrStudentId);
  bool isStudentIgnored(const QString &clientIdOrStudentId) const;
  void setAllowPublicChat(bool allow);
  void broadcastChat(const QString &from, const QString &message);

signals:
  void stateChanged(ServerState state);
  void clientConnected(const QString &clientId);
  void clientDisconnected(const QString &clientId);
  void authenticationFailed(const QString &clientId, const QString &reason);
  void heartbeatTimeout(const QString &clientId);
  void studentHandStateChanged(const QString &clientId, bool raised);
  void studentIgnoredChanged(const QString &clientId, bool ignored);
  void chatMessageReceived(const QString &from, const QString &message);

private slots:
  void onNewConnection();
  void onReadyRead();
  void onDisconnected();
  void onHeartbeatTimer();

private:
  void processMessage(QTcpSocket *socket, const QByteArray &data);
  void sendResponse(QTcpSocket *socket, const QString &type, const QJsonObject &data);
  void handleAuthRequest(QTcpSocket *socket, const QJsonObject &authData);
  void handleSignInRequest(QTcpSocket *socket, const QJsonObject &signInData);

  QTcpServer m_server;
  QString m_password;
  QString m_groupName;
  ServerState m_state = ServerState::SS0_STOPPED;

  struct ClientInfo {
    QTcpSocket *socket = nullptr;
    QString clientId;
    QString studentId;
    QString studentName;
    QString classCode;
    QString sessionToken;
    qint64 lastHeartbeat = 0;
    bool authenticated = false;
    bool signedIn = false;
    bool handRaised = false;
    bool ignored = false;
  };
  QMap<QTcpSocket*, ClientInfo> m_clients;
  QMap<QString, QTcpSocket*> m_sessionTokens;
  QMap<QTcpSocket*, QByteArray> m_readBuffers;
  QSet<QString> m_ignoredStudentIds;

  QTimer m_heartbeatTimer;
  static constexpr int kHeartbeatInterval = 10000;  // 10 seconds
  static constexpr int kHeartbeatTimeout = 30000;   // 30 seconds
  bool m_allowPublicChat = false;
};