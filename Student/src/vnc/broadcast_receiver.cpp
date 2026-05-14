#include "vnc/broadcast_receiver.h"
#include "vnc/vnc_viewer_widget.h"
#include <QDebug>

BroadcastReceiver::BroadcastReceiver(QObject* parent)
    : QObject(parent)
{
}

BroadcastReceiver::~BroadcastReceiver()
{
    handleBroadcastStop();
}

void BroadcastReceiver::handleBroadcastStart(const QJsonObject& data)
{
    if (m_isReceiving) {
        handleBroadcastStop();
    }

    QString host = data["vnc_ip"].toString();
    int port = data["vnc_port"].toInt();
    QString password = data["password"].toString();

    qDebug() << "Starting broadcast receiver:" << host << ":" << port;

    m_viewerWidget = new VncViewerWidget();
    connect(m_viewerWidget, &VncViewerWidget::connected, this, [this, host, port, password]() {
        m_isReceiving = true;
        emit broadcastStarted(host, port, password);
    });
    connect(m_viewerWidget, &VncViewerWidget::disconnected, this, [this]() {
        m_isReceiving = false;
        emit broadcastStopped();
    });
    connect(m_viewerWidget, &VncViewerWidget::connectionError, this, [this](const QString& msg) {
        qWarning() << "Broadcast connection error:" << msg;
        m_isReceiving = false;
        emit broadcastStopped();
    });

    m_viewerWidget->connectToServer(host, port, password);
}

void BroadcastReceiver::handleBroadcastStop()
{
    if (m_viewerWidget) {
        m_viewerWidget->disconnectFromServer();
        delete m_viewerWidget;
        m_viewerWidget = nullptr;
    }
    m_isReceiving = false;
    emit broadcastStopped();
}