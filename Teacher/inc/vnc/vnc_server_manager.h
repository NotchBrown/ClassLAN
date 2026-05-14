#ifndef VNC_SERVER_MANAGER_H
#define VNC_SERVER_MANAGER_H

#include <QObject>
#include <QThread>
#include <QTimer>
#include <QMutex>
#include <rfb/rfb.h>
#include <windows.h>
#include <dxgi1_2.h>
#include <d3d11.h>

struct PTR_INFO {
    DXGI_OUTDUPL_POINTER_SHAPE_INFO ShapeInfo;
    UINT BufferSize;
    BYTE* PtrShapeBuffer;
    POINT Position;
    bool Visible;
    INT WhoUpdatedPositionLast;
    LARGE_INTEGER LastTimeStamp;
    PTR_INFO() : BufferSize(0), PtrShapeBuffer(nullptr), Visible(false),
                 WhoUpdatedPositionLast(0) {
        memset(&Position, 0, sizeof(POINT));
        memset(&LastTimeStamp, 0, sizeof(LARGE_INTEGER));
    }
};

class ServerWorker;
class ScreenCaptureThread;

class VncServerManager : public QObject
{
    Q_OBJECT
public:
    enum class ServerMode {
        BroadcastOnly,
        Interactive,
        MonitorOnly
    };

    explicit VncServerManager(QObject* parent = nullptr);
    ~VncServerManager();

    int getPort() const;
    bool isRunning() const;

public slots:
    bool startServer(ServerMode mode = ServerMode::BroadcastOnly, const QString& password = "");
    void stopServer();

signals:
    void serverStarted(int port);
    void serverStopped();
    void errorOccurred(const QString& error);

private slots:
    void onServerStarted();
    void onServerError(const QString& error);
    void onFrameCaptured(int x, int y, int width, int height);
    void onDxgiInitialized(int width, int height);

private:
    bool findAvailablePort();

    int m_port = 0;
    ServerMode m_mode = ServerMode::BroadcastOnly;
    bool m_running = false;
    unsigned char* m_framebuffer = nullptr;
    int m_screenWidth = 0;
    int m_screenHeight = 0;
    int m_captureInterval = 100;
    bool m_initialized = false;
    QMutex* m_framebufferMutex = nullptr;

    QTimer* m_captureTimer = nullptr;
    QThread* m_workerThread = nullptr;
    ServerWorker* m_serverWorker = nullptr;
    ScreenCaptureThread* m_captureThread = nullptr;
};

class ServerWorker : public QObject
{
    Q_OBJECT
public:
    ServerWorker(int port, unsigned char* framebuffer, int width, int height, QMutex* mutex);
    ~ServerWorker();

    void stop();
    void markFramebufferDirty(int x, int y, int w, int h);

public slots:
    void run();

signals:
    void serverStarted();
    void serverError(const QString& error);
    void finished();

private:
    int m_port;
    unsigned char* m_framebuffer;
    int m_screenWidth;
    int m_screenHeight;
    QMutex* m_framebufferMutex;
    bool m_running;
    rfbScreenInfoPtr m_rfbScreen;
};

class ScreenCaptureThread : public QThread
{
    Q_OBJECT
public:
    explicit ScreenCaptureThread(QObject* parent = nullptr);
    void stop();
    void setCaptureInterval(int interval);

    unsigned char* framebuffer() const;
    int screenWidth() const;
    int screenHeight() const;
    QMutex* framebufferMutex();

signals:
    void framebufferCaptured(int x, int y, int width, int height);
    void dxgiInitialized(int width, int height);

protected:
    void run() override;

private:
    bool initD3D(ID3D11Device** ppDevice, ID3D11DeviceContext** ppContext);
    bool initDXGI(ID3D11Device* pDevice, IDXGIOutputDuplication** ppDeskDupl, int& width, int& height);
    void drawPointer(PTR_INFO* ptrInfo);

    bool m_running = false;
    int m_captureInterval = 33;
    unsigned char* m_framebuffer = nullptr;
    int m_screenWidth = 0;
    int m_screenHeight = 0;
    QMutex m_framebufferMutex;
};

#endif // VNC_SERVER_MANAGER_H