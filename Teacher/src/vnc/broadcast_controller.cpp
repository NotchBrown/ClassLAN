#include "vnc/broadcast_controller.h"
#include "server/class_server.h"
#include <QNetworkInterface>
#include <QHostAddress>
#include <QDebug>

namespace teacher {

BroadcastController::BroadcastController(ClassServer* server, QObject* parent)
    : QObject(parent)
    , m_classServer(server)
    , m_vncServer(new VncServerManager(this))
{
    connect(m_vncServer, &VncServerManager::serverStarted, this, &BroadcastController::onServerStarted);
    connect(m_vncServer, &VncServerManager::serverStopped, this, &BroadcastController::onServerStopped);
    connect(m_vncServer, &VncServerManager::errorOccurred, this, &BroadcastController::onServerError);
}

BroadcastController::~BroadcastController()
{
    stopBroadcast();
}

void BroadcastController::setClassServer(ClassServer* server)
{
    m_classServer = server;
}

QString BroadcastController::getLocalIpAddress()
{
    QList<QHostAddress> addresses = QNetworkInterface::allAddresses();
    for (const QHostAddress& addr : addresses) {
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback()) {
            return addr.toString();
        }
    }
    return "127.0.0.1";
}

bool BroadcastController::startBroadcast(const QString& password)
{
    if (m_broadcasting) {
        qWarning() << "Broadcast is already running";
        return false;
    }

    if (!m_classServer) {
        emit broadcastError("ClassServer not set");
        return false;
    }

    m_currentPassword = password;
    
    // Start VNC server in broadcast mode
    bool success = m_vncServer->startServer(VncServerManager::ServerMode::BroadcastOnly, password);
    
    if (!success) {
        emit broadcastError("Failed to start VNC server");
    }
    
    return success;
}

void BroadcastController::stopBroadcast()
{
    if (!m_broadcasting) return;

    // Send stop message first
    sendBroadcastStopMessage();
    
    // Stop VNC server
    m_vncServer->stopServer();
}

bool BroadcastController::isBroadcasting() const
{
    return m_broadcasting;
}

int BroadcastController::getBroadcastPort() const
{
    return m_vncServer->getPort();
}

void BroadcastController::onServerStarted(int port)
{
    m_broadcasting = true;
    QString ip = getLocalIpAddress();
    
    qDebug() << "Broadcast started on" << ip << ":" << port;
    
    // Send broadcast start message to all clients
    sendBroadcastStartMessage();
    
    emit broadcastStarted(ip, port);
}

void BroadcastController::onServerStopped()
{
    m_broadcasting = false;
    emit broadcastStopped();
}

void BroadcastController::onServerError(const QString& message)
{
    m_broadcasting = false;
    emit broadcastError(message);
}

void BroadcastController::sendBroadcastStartMessage()
{
    if (!m_classServer) return;

    QJsonObject data;
    data["vnc_ip"] = getLocalIpAddress();
    data["vnc_port"] = m_vncServer->getPort();
    data["password"] = m_currentPassword;
    data["is_teacher"] = true;

    m_classServer->broadcastMessage("VNC_BROADCAST_START", data);
}

void BroadcastController::sendBroadcastStopMessage()
{
    if (!m_classServer) return;

    QJsonObject data;
    m_classServer->broadcastMessage("VNC_BROADCAST_STOP", data);
}

} // namespace teacher
