#ifndef VNC_VIEWER_WIDGET_H
#define VNC_VIEWER_WIDGET_H

#include <QWidget>
#include <QImage>
#include <QThread>
#include <QMutex>
#include <rfb/rfbclient.h>

class VncClientWorker;

class VncViewerWidget : public QWidget
{
    Q_OBJECT
public:
    explicit VncViewerWidget(QWidget* parent = nullptr);
    ~VncViewerWidget();

    bool connectToServer(const QString& host, int port, const QString& password = "");
    void disconnectFromServer();

    void takeScreenshot();
    void zoomIn();
    void zoomOut();
    void zoomOriginal();
    void zoomFit();

signals:
    void connected();
    void disconnected();
    void connectionError(const QString& error);

private slots:
    void onConnected(int width, int height);
    void onDisconnected();
    void onConnectionError(const QString& error);
    void onFrameBufferUpdated(const QImage& framebuffer);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    bool m_connected;
    double m_zoomFactor;
    QImage m_framebuffer;
    QMutex m_framebufferMutex;
    
    VncClientWorker* m_worker;
    QThread* m_workerThread;
};

class VncClientWorker : public QObject
{
    Q_OBJECT
public:
    VncClientWorker(const QString& host, int port, const QString& password);
    ~VncClientWorker();

    void run();
    void stop();

signals:
    void connected(int width, int height);
    void disconnected();
    void connectionError(const QString& error);
    void frameBufferUpdated(const QImage& framebuffer);

public:
    void onFrameBufferUpdate(rfbClient* client, int x, int y, int w, int h);

private:
    void cleanup();

    QString m_host;
    int m_port;
    QString m_password;
    bool m_connected;
    rfbClient* m_rfbClient;
    QImage m_framebuffer;
    QMutex m_framebufferMutex;
    int m_width;
    int m_height;
};

#endif // VNC_VIEWER_WIDGET_H