#ifndef BROADCAST_CONTROLLER_H
#define BROADCAST_CONTROLLER_H

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QSettings>
#include "vnc_server_manager.h"

class ClassServer;

namespace teacher {

class BroadcastController : public QObject
{
    Q_OBJECT

public:
    explicit BroadcastController(ClassServer* server, QObject* parent = nullptr);
    ~BroadcastController();

    void setClassServer(ClassServer* server);
    bool startBroadcast(const QString& password);
    void stopBroadcast();
    bool isBroadcasting() const;
    int getBroadcastPort() const;

signals:
    void broadcastStarted(const QString& ip, int port);
    void broadcastStopped();
    void broadcastError(const QString& message);

private slots:
    void onServerStarted(int port);
    void onServerStopped();
    void onServerError(const QString& message);

private:
    QString getLocalIpAddress();
    void sendBroadcastStartMessage();
    void sendBroadcastStopMessage();

    VncServerManager* m_vncServer;
    ClassServer* m_classServer;
    QString m_currentPassword;
    bool m_broadcasting = false;
};

} // namespace teacher

#endif // BROADCAST_CONTROLLER_H
