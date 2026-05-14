#ifndef BROADCAST_RECEIVER_H
#define BROADCAST_RECEIVER_H

#include <QObject>
#include <QJsonObject>

class VncViewerWidget;

class BroadcastReceiver : public QObject
{
    Q_OBJECT

public:
    explicit BroadcastReceiver(QObject* parent = nullptr);
    ~BroadcastReceiver();

    void handleBroadcastStart(const QJsonObject& data);
    void handleBroadcastStop();

signals:
    void broadcastStarted(const QString& host, int port, const QString& password);
    void broadcastStopped();

private:
    VncViewerWidget* m_viewerWidget = nullptr;
    bool m_isReceiving = false;
};

#endif // BROADCAST_RECEIVER_H