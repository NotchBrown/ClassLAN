#pragma once

#include <QObject>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QMap>
#include <QSet>
#include <memory>
#include <QSslSocket>
#include <QSslServer>
#include <QSslCertificate>
#include <QSslKey>
#include "main.h"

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
  void broadcastMessage(const QString &type, const QJsonObject &data);
  void setScreenConfig(int intervalMs, int jpgQuality);
  const teacher::ScreenConfig &getScreenConfig() const { return m_screenConfig; }
  
  // Request immediate screen capture from all online students
  void requestScreenCapture();
  
  // Set temporary fast refresh for a specific client
  void setFastScreenRefresh(const QString &clientId, bool enable);
  
  // Get cached screen image for a client
  struct ScreenImage {
    QByteArray jpegData;
    int width = 0;
    int height = 0;
    qint64 timestamp = 0;
  };
  bool getScreenImage(const QString &clientId, ScreenImage &image) const {
    auto it = m_clientScreens.find(clientId);
    if (it != m_clientScreens.end()) {
      image = it.value();
      return true;
    }
    return false;
  }

signals:
  void stateChanged(ServerState state);
  void clientConnected(const QString &clientId, const QString &studentId, const QString &studentName);
  void clientDisconnected(const QString &clientId, const QString &studentId);
  void authenticationFailed(const QString &clientId, const QString &reason);
  void heartbeatTimeout(const QString &clientId, const QString &studentId);
  void studentHandStateChanged(const QString &clientId, const QString &studentId, const QString &studentName, bool raised);
  void studentIgnoredChanged(const QString &clientId, const QString &studentId, bool ignored);
  void chatMessageReceived(const QString &from, const QString &message);
  void screenCaptureReceived(const QString &clientId, const QString &studentId, const QByteArray &jpegData, int width, int height);

private slots:
  void onNewConnection();
  void onReadyRead();
  void onDisconnected();
  void onHeartbeatTimer();
  void onSslErrors(const QList<QSslError> &errors);
  void onClientEncrypted();

private:
  void processMessage(QSslSocket *socket, const QByteArray &data);
  void sendResponse(QSslSocket *socket, const QString &type, const QJsonObject &data);
  void handleAuthRequest(QSslSocket *socket, const QJsonObject &authData);
  void handleSignInRequest(QSslSocket *socket, const QJsonObject &signInData);
  bool loadSslCertificate();
  void handleNewClientConnection(QSslSocket *socket);

  QSslServer m_server;
  QString m_password;
  QString m_groupName;
  ServerState m_state = ServerState::SS0_STOPPED;

  struct ClientInfo {
    QSslSocket *socket = nullptr;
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
  QMap<QSslSocket*, ClientInfo> m_clients;
  QMap<QString, QSslSocket*> m_sessionTokens;
  QMap<QSslSocket*, QByteArray> m_readBuffers;
  QSet<QString> m_ignoredStudentIds;

  // Screen capture configuration
  teacher::ScreenConfig m_screenConfig;
  teacher::ScreenConfig m_screenConfigOriginal;  // Original config for restoration
  
  // Cache latest screen image per client (clientId -> JPEG data)
  QMap<QString, ClassServer::ScreenImage> m_clientScreens;
  
  // Track clients with active screen view
  QSet<QString> m_activeScreenViewClients;
  
  // Broadcast screen config to a specific client
  void sendScreenConfigToClient(QSslSocket *socket);

  QTimer m_heartbeatTimer;
  static constexpr int kHeartbeatInterval = 10000;  // 10 seconds
  static constexpr int kHeartbeatTimeout = 30000;   // 30 seconds
  bool m_allowPublicChat = false;
};