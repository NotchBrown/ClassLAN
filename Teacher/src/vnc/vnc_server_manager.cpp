#include "vnc/vnc_server_manager.h"
#include <QScreen>
#include <QGuiApplication>
#include <QPixmap>
#include <QDebug>
#include <QTcpServer>
#include <QHostAddress>
#include <QElapsedTimer>
#include <rfb/rfb.h>
#include <d3d11.h>

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d11.lib")

static void rfbLogNone(const char* format, ...) {
    Q_UNUSED(format);
}

ScreenCaptureThread::ScreenCaptureThread(QObject* parent)
    : QThread(parent), m_running(false), m_captureInterval(16) {}

bool ScreenCaptureThread::initD3D(ID3D11Device** ppDevice, ID3D11DeviceContext** ppContext) {
    HRESULT hr;
    D3D_FEATURE_LEVEL featureLevels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0
    };

    D3D_FEATURE_LEVEL featureLevel;
    hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                           D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                           featureLevels, ARRAYSIZE(featureLevels),
                           D3D11_SDK_VERSION, ppDevice, &featureLevel, ppContext);

    if (FAILED(hr)) {
        qWarning() << "Failed to create D3D11 device:" << hr;
        return false;
    }
    return true;
}

bool ScreenCaptureThread::initDXGI(ID3D11Device* pDevice, IDXGIOutputDuplication** ppDeskDupl, int& width, int& height) {
    HRESULT hr;

    IDXGIDevice* pDxgiDevice = nullptr;
    hr = pDevice->QueryInterface(IID_PPV_ARGS(&pDxgiDevice));
    if (FAILED(hr)) {
        qWarning() << "Failed to get IDXGIDevice:" << hr;
        return false;
    }

    IDXGIAdapter* pAdapter = nullptr;
    hr = pDxgiDevice->GetAdapter(&pAdapter);
    pDxgiDevice->Release();
    if (FAILED(hr)) {
        qWarning() << "Failed to get adapter:" << hr;
        return false;
    }

    IDXGIOutput* pOutput = nullptr;
    hr = pAdapter->EnumOutputs(0, &pOutput);
    pAdapter->Release();
    if (FAILED(hr)) {
        qWarning() << "Failed to enumerate outputs:" << hr;
        return false;
    }

    IDXGIOutput1* pOutput1 = nullptr;
    hr = pOutput->QueryInterface(IID_PPV_ARGS(&pOutput1));
    pOutput->Release();
    if (FAILED(hr)) {
        qWarning() << "Failed to get IDXGIOutput1:" << hr;
        return false;
    }

    hr = pOutput1->DuplicateOutput(pDevice, ppDeskDupl);
    pOutput1->Release();
    if (FAILED(hr)) {
        qWarning() << "Failed to duplicate output:" << hr;
        if (hr == DXGI_ERROR_NOT_CURRENTLY_AVAILABLE) {
            qWarning() << "Another application may be using the output";
        }
        return false;
    }

    DXGI_OUTPUT_DESC desc;
    pOutput->GetDesc(&desc);
    width = desc.DesktopCoordinates.right - desc.DesktopCoordinates.left;
    height = desc.DesktopCoordinates.bottom - desc.DesktopCoordinates.top;

    return true;
}

void ScreenCaptureThread::run() {
    HRESULT hr;

    ID3D11Device* pDevice = nullptr;
    ID3D11DeviceContext* pContext = nullptr;
    if (!initD3D(&pDevice, &pContext)) {
        return;
    }

    IDXGIOutputDuplication* pDeskDupl = nullptr;
    int width = 0, height = 0;
    if (!initDXGI(pDevice, &pDeskDupl, width, height)) {
        pContext->Release();
        pDevice->Release();
        return;
    }

    m_screenWidth = width;
    m_screenHeight = height;

    if (m_screenWidth <= 0 || m_screenHeight <= 0) {
        qWarning() << "Invalid screen dimensions:" << m_screenWidth << "x" << m_screenHeight;
        pDeskDupl->Release();
        pContext->Release();
        pDevice->Release();
        return;
    }

    qDebug() << "DXGI Screen capture initialized:" << m_screenWidth << "x" << m_screenHeight;

    const int bytesPerPixel = 4;
    m_framebuffer = new unsigned char[m_screenWidth * m_screenHeight * bytesPerPixel];
    memset(m_framebuffer, 0, m_screenWidth * m_screenHeight * bytesPerPixel);

    ID3D11Texture2D* pAcquiredDesktopTexture = nullptr;
    PTR_INFO ptrInfo;
    bool ptrShapeChanged = true;

    D3D11_TEXTURE2D_DESC texDesc;
    texDesc.Width = m_screenWidth;
    texDesc.Height = m_screenHeight;
    texDesc.MipLevels = 1;
    texDesc.ArraySize = 1;
    texDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    texDesc.SampleDesc.Count = 1;
    texDesc.SampleDesc.Quality = 0;
    texDesc.Usage = D3D11_USAGE_STAGING;
    texDesc.BindFlags = 0;
    texDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    texDesc.MiscFlags = 0;

    ID3D11Texture2D* pStagingTexture = nullptr;
    hr = pDevice->CreateTexture2D(&texDesc, nullptr, &pStagingTexture);
    if (FAILED(hr)) {
        qWarning() << "Failed to create staging texture:" << hr;
        pDeskDupl->Release();
        pContext->Release();
        pDevice->Release();
        delete[] m_framebuffer;
        return;
    }

    emit dxgiInitialized(m_screenWidth, m_screenHeight);

    m_running = true;
    while (m_running) {
        QElapsedTimer timer;
        timer.start();

        DXGI_OUTDUPL_FRAME_INFO frameInfo;
        IDXGIResource* pDesktopResource = nullptr;
        hr = pDeskDupl->AcquireNextFrame(0, &frameInfo, &pDesktopResource);

        if (hr == DXGI_ERROR_WAIT_TIMEOUT) {
            QThread::msleep(1);
            continue;
        }

        if (FAILED(hr)) {
            qWarning() << "Failed to acquire frame:" << hr;
            if (hr == DXGI_ERROR_ACCESS_LOST) {
                qWarning() << "Access lost, reinitializing...";
                pDeskDupl->Release();
                if (initDXGI(pDevice, &pDeskDupl, width, height)) {
                    qDebug() << "DXGI reinitialized";
                }
            }
            continue;
        }

        if (pDesktopResource) {
            ID3D11Texture2D* pTex = nullptr;
            hr = pDesktopResource->QueryInterface(IID_PPV_ARGS(&pTex));
            pDesktopResource->Release();

            if (SUCCEEDED(hr) && pTex) {
                pContext->CopySubresourceRegion(pStagingTexture, 0, 0, 0, 0, pTex, 0, nullptr);

                D3D11_MAPPED_SUBRESOURCE mapped;
                hr = pContext->Map(pStagingTexture, 0, D3D11_MAP_READ, 0, &mapped);
                if (SUCCEEDED(hr)) {
                    QMutexLocker locker(&m_framebufferMutex);

                    const unsigned char* src = reinterpret_cast<const unsigned char*>(mapped.pData);
                    unsigned char* dst = m_framebuffer;
                    int srcPitch = mapped.RowPitch;
                    int dstPitch = m_screenWidth * 4;

                    for (int y = 0; y < m_screenHeight; ++y) {
                        if (srcPitch == dstPitch) {
                            memcpy(dst, src, dstPitch);
                        } else {
                            int copySize = qMin(srcPitch, dstPitch);
                            memcpy(dst, src, copySize);
                        }
                        src += srcPitch;
                        dst += dstPitch;
                    }

                    pContext->Unmap(pStagingTexture, 0);
                }
                pTex->Release();
            }
        }

        if (frameInfo.PointerShapeBufferSize > 0) {
            if (ptrInfo.PtrShapeBuffer && frameInfo.PointerShapeBufferSize > ptrInfo.BufferSize) {
                delete[] ptrInfo.PtrShapeBuffer;
                ptrInfo.PtrShapeBuffer = nullptr;
            }
            if (!ptrInfo.PtrShapeBuffer) {
                ptrInfo.PtrShapeBuffer = new BYTE[frameInfo.PointerShapeBufferSize];
                ptrInfo.BufferSize = frameInfo.PointerShapeBufferSize;
            }
            UINT bufferSizeRequired = 0;
            hr = pDeskDupl->GetFramePointerShape(frameInfo.PointerShapeBufferSize, ptrInfo.PtrShapeBuffer, &bufferSizeRequired, &ptrInfo.ShapeInfo);
            if (SUCCEEDED(hr)) {
                ptrShapeChanged = true;
            }
        }

        if (frameInfo.LastMouseUpdateTime.QuadPart != 0) {
            ptrInfo.Position.x = frameInfo.PointerPosition.Position.x;
            ptrInfo.Position.y = frameInfo.PointerPosition.Position.y;
            ptrInfo.Visible = frameInfo.PointerPosition.Visible != 0;
        }

        if (m_captureCursor && ptrInfo.Visible && ptrInfo.PtrShapeBuffer) {
            QMutexLocker locker(&m_framebufferMutex);
            drawPointer(&ptrInfo);
        }

        pDeskDupl->ReleaseFrame();

        emit framebufferCaptured(0, 0, m_screenWidth, m_screenHeight);

        qint64 elapsed = timer.elapsed();
        qint64 sleepTime = qMax(1LL, m_captureInterval - elapsed);
        QThread::msleep(static_cast<unsigned long>(sleepTime));
    }

    if (ptrInfo.PtrShapeBuffer) {
        delete[] ptrInfo.PtrShapeBuffer;
    }
    if (pStagingTexture) {
        pStagingTexture->Release();
    }
    pDeskDupl->Release();
    pContext->Release();
    pDevice->Release();

    if (m_framebuffer) {
        delete[] m_framebuffer;
        m_framebuffer = nullptr;
    }
}

void ScreenCaptureThread::drawPointer(PTR_INFO* ptrInfo) {
    if (!ptrInfo || !ptrInfo->PtrShapeBuffer || !ptrInfo->Visible) {
        return;
    }

    UINT width = ptrInfo->ShapeInfo.Width;
    UINT height = ptrInfo->ShapeInfo.Height;
    UINT pitch = ptrInfo->ShapeInfo.Pitch;

    int startX = ptrInfo->Position.x;
    int startY = ptrInfo->Position.y;

    if (ptrInfo->ShapeInfo.Type == DXGI_OUTDUPL_POINTER_SHAPE_TYPE_COLOR) {
        // Color cursor - 32-bit RGBA
        for (UINT y = 0; y < height; ++y) {
            int dstY = startY + y;
            if (dstY < 0 || dstY >= m_screenHeight) continue;

            for (UINT x = 0; x < width; ++x) {
                int dstX = startX + x;
                if (dstX < 0 || dstX >= m_screenWidth) continue;

                const unsigned char* srcPixel = ptrInfo->PtrShapeBuffer + y * pitch + x * 4;
                unsigned char* dstPixel = m_framebuffer + dstY * m_screenWidth * 4 + dstX * 4;

                unsigned char alpha = srcPixel[3];
                if (alpha > 0) {
                    float alphaF = alpha / 255.0f;
                    dstPixel[0] = (unsigned char)(srcPixel[0] * alphaF + dstPixel[0] * (1 - alphaF));
                    dstPixel[1] = (unsigned char)(srcPixel[1] * alphaF + dstPixel[1] * (1 - alphaF));
                    dstPixel[2] = (unsigned char)(srcPixel[2] * alphaF + dstPixel[2] * (1 - alphaF));
                    dstPixel[3] = 255;
                }
            }
        }
    } else if (ptrInfo->ShapeInfo.Type == DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MONOCHROME) {
        // Monochrome cursor - 1-bit per pixel with XOR and AND masks
        UINT rowBytes = (width + 7) / 8;
        BYTE* xorMask = ptrInfo->PtrShapeBuffer;
        BYTE* andMask = ptrInfo->PtrShapeBuffer + rowBytes * height;

        for (UINT y = 0; y < height; ++y) {
            int dstY = startY + y;
            if (dstY < 0 || dstY >= m_screenHeight) continue;

            for (UINT x = 0; x < width; ++x) {
                int dstX = startX + x;
                if (dstX < 0 || dstX >= m_screenWidth) continue;

                unsigned char* dstPixel = m_framebuffer + dstY * m_screenWidth * 4 + dstX * 4;

                UINT byteIdx = x / 8;
                UINT bitIdx = 7 - (x % 8);
                bool xorBit = (xorMask[y * rowBytes + byteIdx] >> bitIdx) & 1;
                bool andBit = (andMask[y * rowBytes + byteIdx] >> bitIdx) & 1;

                if (!andBit) {
                    continue;
                }

                if (xorBit) {
                    dstPixel[0] = 255 - dstPixel[0];
                    dstPixel[1] = 255 - dstPixel[1];
                    dstPixel[2] = 255 - dstPixel[2];
                } else {
                    dstPixel[0] = 255;
                    dstPixel[1] = 255;
                    dstPixel[2] = 255;
                }
                dstPixel[3] = 255;
            }
        }
    } else {
        // Unknown cursor type - draw a simple placeholder
        int cursorSize = qMin((int)width, (int)height);
        cursorSize = qMin(cursorSize, 32);
        
        for (int y = 0; y < cursorSize; ++y) {
            int dstY = startY + y;
            if (dstY < 0 || dstY >= m_screenHeight) continue;

            for (int x = 0; x < cursorSize; ++x) {
                int dstX = startX + x;
                if (dstX < 0 || dstX >= m_screenWidth) continue;

                unsigned char* dstPixel = m_framebuffer + dstY * m_screenWidth * 4 + dstX * 4;
                
                if (x == cursorSize/2 || y == cursorSize/2) {
                    dstPixel[0] = 255;
                    dstPixel[1] = 0;
                    dstPixel[2] = 0;
                    dstPixel[3] = 255;
                }
            }
        }
    }
}

void ScreenCaptureThread::stop() {
    m_running = false;
}

unsigned char* ScreenCaptureThread::framebuffer() const {
    return m_framebuffer;
}

int ScreenCaptureThread::screenWidth() const {
    return m_screenWidth;
}

int ScreenCaptureThread::screenHeight() const {
    return m_screenHeight;
}

QMutex* ScreenCaptureThread::framebufferMutex() {
    return &m_framebufferMutex;
}

void ScreenCaptureThread::setCaptureInterval(int interval) {
    m_captureInterval = interval;
}

void ScreenCaptureThread::setCaptureCursor(bool capture) {
    m_captureCursor = capture;
}

VncServerManager::VncServerManager(QObject* parent)
    : QObject(parent),
      m_port(0),
      m_running(false),
      m_framebuffer(nullptr),
      m_screenWidth(0),
      m_screenHeight(0),
      m_initialized(false),
      m_framebufferMutex(new QMutex()),
      m_captureThread(nullptr),
      m_captureTimer(nullptr)
{
}

void VncServerManager::setServerSettings(const ServerSettings& settings)
{
    m_settings = settings;
}

VncServerManager::ServerSettings VncServerManager::getServerSettings() const
{
    return m_settings;
}

VncServerManager::~VncServerManager()
{
    stopServer();
    delete m_framebufferMutex;
}

int VncServerManager::getPort() const
{
    return m_port;
}

bool VncServerManager::isRunning() const
{
    return m_running;
}

bool VncServerManager::startServer(ServerMode mode, const QString& password) {
    if (m_running) {
        qWarning() << "Server is already running";
        return false;
    }

    qDebug() << "Starting VNC server...";

    if (!findAvailablePort()) {
        qWarning() << "No available port found";
        emit errorOccurred("No available port found");
        return false;
    }

    qDebug() << "Using port:" << m_port;
    qDebug() << "Capture interval:" << m_settings.captureInterval << "ms";
    qDebug() << "Defer update time:" << m_settings.deferUpdateTime << "ms";
    qDebug() << "Max rects per update:" << m_settings.maxRectsPerUpdate;
    qDebug() << "Capture cursor:" << m_settings.captureCursor;

    m_captureThread = new ScreenCaptureThread();
    m_captureThread->setCaptureInterval(m_settings.captureInterval);
    m_captureThread->setCaptureCursor(m_settings.captureCursor);

    connect(m_captureThread, &ScreenCaptureThread::dxgiInitialized, this, &VncServerManager::onDxgiInitialized);
    connect(m_captureThread, &ScreenCaptureThread::framebufferCaptured, this, &VncServerManager::onFrameCaptured);

    m_captureThread->start();

    return true;
}

void VncServerManager::onDxgiInitialized(int width, int height) {
    qDebug() << "DXGI initialized with:" << width << "x" << height;

    m_framebuffer = m_captureThread->framebuffer();
    m_screenWidth = width;
    m_screenHeight = height;
    m_framebufferMutex = m_captureThread->framebufferMutex();

    qDebug() << "Framebuffer initialized:" << m_screenWidth << "x" << m_screenHeight;

    m_workerThread = new QThread();
    m_serverWorker = new ServerWorker(m_port, m_framebuffer, m_screenWidth, m_screenHeight, m_framebufferMutex, m_settings);

    connect(m_workerThread, &QThread::started, m_serverWorker, &ServerWorker::run);
    connect(m_serverWorker, &ServerWorker::serverStarted, this, &VncServerManager::onServerStarted);
    connect(m_serverWorker, &ServerWorker::serverError, this, &VncServerManager::onServerError);
    connect(m_serverWorker, &ServerWorker::finished, m_workerThread, &QThread::quit);
    connect(m_workerThread, &QThread::finished, m_workerThread, &QThread::deleteLater);
    connect(m_workerThread, &QThread::finished, m_serverWorker, &ServerWorker::deleteLater);

    m_serverWorker->moveToThread(m_workerThread);
    m_workerThread->start();
}

void VncServerManager::onFrameCaptured(int x, int y, int width, int height)
{
    if (m_serverWorker && m_running && width > 0 && height > 0) {
        m_serverWorker->markFramebufferDirty(x, y, width, height);
    }
}

void VncServerManager::onServerStarted()
{
    m_running = true;
    qDebug() << "VNC server started on port" << m_port;
    emit serverStarted(m_port);
}

void VncServerManager::onServerError(const QString& error)
{
    qWarning() << "VNC server error:" << error;
    stopServer();
    emit errorOccurred(error);
}

bool VncServerManager::findAvailablePort() {
    QTcpServer server;
    if (server.listen(QHostAddress::Any, 0)) {
        m_port = server.serverPort();
        server.close();
        qDebug() << "OS assigned port:" << m_port;
        return true;
    }

    for (int port : {5900, 5901, 5902, 6000, 6001}) {
        QTcpServer s;
        if (s.listen(QHostAddress::Any, port)) {
            m_port = port;
            s.close();
            qDebug() << "Using fallback port:" << m_port;
            return true;
        }
    }

    return false;
}

void VncServerManager::stopServer() {
    m_running = false;

    if (m_serverWorker) {
        m_serverWorker->stop();
    }

    if (m_workerThread && m_workerThread->isRunning()) {
        m_workerThread->quit();
        m_workerThread->wait(3000);
        m_workerThread = nullptr;
        m_serverWorker = nullptr;
    }

    if (m_captureThread) {
        m_captureThread->stop();
        m_captureThread->quit();
        m_captureThread->wait(3000);
        delete m_captureThread;
        m_captureThread = nullptr;
    }

    if (m_captureTimer) {
        m_captureTimer->stop();
        delete m_captureTimer;
        m_captureTimer = nullptr;
    }

    m_framebuffer = nullptr;
    m_port = 0;
    m_screenWidth = 0;
    m_screenHeight = 0;

    emit serverStopped();
}

ServerWorker::ServerWorker(int port, unsigned char* framebuffer, int width, int height, 
                           QMutex* mutex, const VncServerManager::ServerSettings& settings)
    : m_port(port),
      m_framebuffer(framebuffer),
      m_screenWidth(width),
      m_screenHeight(height),
      m_framebufferMutex(mutex),
      m_running(false),
      m_rfbScreen(nullptr),
      m_settings(settings)
{
}

ServerWorker::~ServerWorker()
{
    stop();
}

void ServerWorker::run()
{
    qDebug() << "Starting VNC server worker on port" << m_port;

    rfbLogEnable(0);
    rfbLog = rfbLogNone;
    rfbErr = rfbLogNone;

    static int argc = 0;
    static char** argv = nullptr;

    m_rfbScreen = rfbGetScreen(&argc, argv, m_screenWidth, m_screenHeight, 8, 3, 4);
    if (!m_rfbScreen) {
        emit serverError("Failed to create RFB screen");
        return;
    }

    m_rfbScreen->frameBuffer = reinterpret_cast<char*>(m_framebuffer);
    m_rfbScreen->desktopName = (char*)"ClassLAN Broadcast";
    m_rfbScreen->alwaysShared = true;
    m_rfbScreen->handleEventsEagerly = true;
    
    // Optimized settings for better performance
    m_rfbScreen->deferUpdateTime = 15;
    m_rfbScreen->cursor = nullptr;
    m_rfbScreen->port = m_port;
    m_rfbScreen->ipv6port = m_port;

    m_rfbScreen->serverFormat.redShift = 0;
    m_rfbScreen->serverFormat.greenShift = 8;
    m_rfbScreen->serverFormat.blueShift = 16;
    m_rfbScreen->serverFormat.redMax = 255;
    m_rfbScreen->serverFormat.greenMax = 255;
    m_rfbScreen->serverFormat.blueMax = 255;
    m_rfbScreen->serverFormat.trueColour = true;
    m_rfbScreen->serverFormat.bitsPerPixel = 32;
    m_rfbScreen->serverFormat.depth = 24;
    
    // Performance optimizations
    m_rfbScreen->maxRectsPerUpdate = 500;

    rfbInitServer(m_rfbScreen);
    qDebug() << "VNC server initialized";

    m_running = true;
    emit serverStarted();

    while (m_running && m_rfbScreen) {
        rfbProcessEvents(m_rfbScreen, 1000);
        QThread::msleep(1);
    }

    if (m_rfbScreen) {
        rfbShutdownServer(m_rfbScreen, true);
        rfbScreenCleanup(m_rfbScreen);
        m_rfbScreen = nullptr;
    }

    qDebug() << "VNC server worker stopped";
    emit finished();
}

void ServerWorker::stop()
{
    m_running = false;
}

void ServerWorker::markFramebufferDirty(int x, int y, int w, int h)
{
    if (m_rfbScreen && m_running) {
        QMutexLocker locker(m_framebufferMutex);
        rfbMarkRectAsModified(m_rfbScreen, x, y, w, h);
    }
}