#include "vnc/vnc_viewer_widget.h"
#include <QPainter>
#include <QFileDialog>
#include <QDateTime>
#include <rfb/rfbclient.h>
#include <QDebug>
#include <QThread>
#include <QMutex>
#include <QCloseEvent>
#include <winsock2.h>
#include <ws2tcpip.h>

// Tag for client data
static int VncClientWorkerTag = 0;

// Store password for GetPassword callback
static QString g_currentPassword;

char* getPassword(rfbClient* cl) {
    Q_UNUSED(cl);
    if (g_currentPassword.isEmpty()) {
        return nullptr;
    }
    
    char* passwd = (char*)malloc(g_currentPassword.length() + 1);
    strcpy(passwd, g_currentPassword.toUtf8().constData());
    return passwd;
}

// Hook function for framebuffer updates
void hookGotFrameBufferUpdate(rfbClient* client, int x, int y, int w, int h) {
    void* data = rfbClientGetClientData(client, &VncClientWorkerTag);
    if (!data) return;
    
    VncClientWorker* worker = reinterpret_cast<VncClientWorker*>(data);
    if (worker) {
        worker->onFrameBufferUpdate(client, x, y, w, h);
    }
}

// VncClientWorker implementation
VncClientWorker::VncClientWorker(const QString& host, int port, const QString& password, const VncClientSettings& settings)
    : m_host(host),
      m_port(port),
      m_password(password),
      m_connected(false),
      m_rfbClient(nullptr),
      m_width(0),
      m_height(0),
      m_settings(settings)
{
}

VncClientWorker::~VncClientWorker()
{
    stop();
}

void VncClientWorker::run()
{
    qDebug() << "Starting VNC client worker for" << m_host << ":" << m_port;
    
    m_rfbClient = rfbGetClient(8, 3, 4);
    if (!m_rfbClient) {
        emit connectionError("Failed to create VNC client");
        return;
    }

    // Set user data for callbacks
    rfbClientSetClientData(m_rfbClient, &VncClientWorkerTag, this);

    // Make a copy of host string
    m_rfbClient->serverHost = strdup(m_host.toUtf8().constData());
    m_rfbClient->serverPort = m_port;
    
    // Set password callback
    if (!m_password.isEmpty()) {
        g_currentPassword = m_password;
        m_rfbClient->GetPassword = getPassword;
    }

    // Set framebuffer update callback
    m_rfbClient->GotFrameBufferUpdate = hookGotFrameBufferUpdate;

    // Set timeout
    m_rfbClient->connectTimeout = 10;
    m_rfbClient->readTimeout = 30;
    
    // Request encodings from server settings
    m_rfbClient->appData.encodingsString = strdup(m_settings.encodings.toUtf8().constData());

    if (rfbInitClient(m_rfbClient, nullptr, nullptr) == FALSE) {
        QString error = QString("Failed to initialize VNC client. Host: %1:%2").arg(m_host).arg(m_port);
        qWarning() << error;
        emit connectionError(error);
        cleanup();
        return;
    }

    // Initialize framebuffer
    m_width = m_rfbClient->width;
    m_height = m_rfbClient->height;
    
    qDebug() << "VNC client connected. Framebuffer:" << m_width << "x" << m_height;

    // Allocate framebuffer
    m_framebufferMutex.lock();
    m_framebuffer = QImage(m_width, m_height, QImage::Format_RGB32);
    m_framebuffer.fill(Qt::black);
    m_framebufferMutex.unlock();

    m_connected = true;
    emit connected(m_width, m_height);

    // Event loop
    while (m_connected && m_rfbClient) {
        if (!m_connected) break;
        
        int ret = WaitForMessage(m_rfbClient, 50);
        if (ret < 0) {
            // Connection error or disconnected
            qDebug() << "VNC connection error, exiting event loop";
            break;
        }
        
        if (ret > 0 && m_connected) {
            HandleRFBServerMessage(m_rfbClient);
        }
        
        // Small delay to prevent CPU hogging
        QThread::msleep(1);
    }

    // Cleanup
    qDebug() << "VNC client worker exiting";
    cleanup();
}

void VncClientWorker::stop()
{
    m_connected = false;
    
    if (m_rfbClient) {
        if (m_rfbClient->sock >= 0) {
            shutdown(m_rfbClient->sock, SD_BOTH);
        }
    }
}

void VncClientWorker::cleanup()
{
    if (m_rfbClient) {
        // Free encodingsString if we allocated it
        if (m_rfbClient->appData.encodingsString) {
            free(const_cast<char*>(m_rfbClient->appData.encodingsString));
            m_rfbClient->appData.encodingsString = nullptr;
        }
        rfbClientCleanup(m_rfbClient);
        m_rfbClient = nullptr;
    }
    m_connected = false;
    g_currentPassword.clear();
    emit disconnected();
}

void VncClientWorker::onFrameBufferUpdate(rfbClient* client, int x, int y, int w, int h)
{
    if (!client || !m_connected) {
        return;
    }

    int srcWidth = client->width;
    int srcHeight = client->height;
    
    int clipX = qMax(0, x);
    int clipY = qMax(0, y);
    int clipW = qMin(w, srcWidth - clipX);
    int clipH = qMin(h, srcHeight - clipY);
    
    if (clipW <= 0 || clipH <= 0) {
        return;
    }

    m_framebufferMutex.lock();
    if (m_framebuffer.width() != srcWidth || m_framebuffer.height() != srcHeight) {
        m_framebuffer = QImage(srcWidth, srcHeight, QImage::Format_RGB32);
    }
    
    for (int row = clipY; row < clipY + clipH; ++row) {
        memcpy(m_framebuffer.scanLine(row) + clipX * 4,
               client->frameBuffer + row * srcWidth * 4 + clipX * 4,
               clipW * 4);
    }
    m_framebufferMutex.unlock();

    // Emit signal with framebuffer copy
    QImage framebufferCopy;
    m_framebufferMutex.lock();
    framebufferCopy = m_framebuffer.copy();
    m_framebufferMutex.unlock();
    
    emit frameBufferUpdated(framebufferCopy);
}

// VncViewerWidget implementation
VncViewerWidget::VncViewerWidget(QWidget* parent)
    : QWidget(parent),
      m_connected(false),
      m_zoomFactor(0.0),
      m_worker(nullptr),
      m_workerThread(nullptr)
{
    setMinimumSize(320, 240);
    setMouseTracking(true);
    
    // Default settings - will be overridden by server settings
    m_vncSettings.encodings = "tight,zrle,raw";
    m_vncSettings.compressLevel = 9;
    m_vncSettings.qualityLevel = 9;
}

void VncViewerWidget::setVncSettings(const VncClientSettings& settings)
{
    m_vncSettings = settings;
}

VncViewerWidget::~VncViewerWidget()
{
    disconnectFromServer();
}

bool VncViewerWidget::connectToServer(const QString& host, int port, const QString& password)
{
    if (m_connected) {
        disconnectFromServer();
    }

    qDebug() << "VncViewerWidget connecting to" << host << ":" << port;
    qDebug() << "Using encodings:" << m_vncSettings.encodings;

    // Create worker object (not a UI component)
    m_worker = new VncClientWorker(host, port, password, m_vncSettings);
    m_workerThread = new QThread();

    // Connect signals and slots
    connect(m_workerThread, &QThread::started, m_worker, &VncClientWorker::run);
    connect(m_worker, &VncClientWorker::connected, this, &VncViewerWidget::onConnected);
    connect(m_worker, &VncClientWorker::disconnected, this, &VncViewerWidget::onDisconnected);
    connect(m_worker, &VncClientWorker::connectionError, this, &VncViewerWidget::onConnectionError);
    connect(m_worker, &VncClientWorker::frameBufferUpdated, this, &VncViewerWidget::onFrameBufferUpdated);
    connect(m_worker, &VncClientWorker::disconnected, m_workerThread, &QThread::quit);
    connect(m_workerThread, &QThread::finished, m_workerThread, &QThread::deleteLater);
    connect(m_workerThread, &QThread::finished, m_worker, &VncClientWorker::deleteLater);

    // Move worker to thread
    m_worker->moveToThread(m_workerThread);
    m_workerThread->start();

    return true;
}

void VncViewerWidget::disconnectFromServer()
{
    if (!m_connected) {
        return;
    }
    
    m_connected = false;
    
    if (m_worker) {
        m_worker->stop();
    }
    
    if (m_workerThread && m_workerThread->isRunning()) {
        m_workerThread->quit();
        if (!m_workerThread->wait(5000)) {
            qWarning() << "Worker thread did not exit gracefully, terminating";
            m_workerThread->terminate();
            m_workerThread->wait();
        }
        m_workerThread = nullptr;
    }
    
    m_worker = nullptr;
    
    m_framebufferMutex.lock();
    m_framebuffer = QImage();
    m_framebufferMutex.unlock();
    
    emit disconnected();
    update();
}

void VncViewerWidget::onConnected(int width, int height)
{
    qDebug() << "VNC viewer connected:" << width << "x" << height;
    m_connected = true;
    emit connected();
}

void VncViewerWidget::onDisconnected()
{
    qDebug() << "VNC viewer disconnected";
    m_connected = false;
    emit disconnected();
}

void VncViewerWidget::onConnectionError(const QString& error)
{
    qWarning() << "VNC connection error:" << error;
    m_connected = false;
    emit connectionError(error);
}

void VncViewerWidget::onFrameBufferUpdated(const QImage& framebuffer)
{
    m_framebufferMutex.lock();
    m_framebuffer = framebuffer;
    m_framebufferMutex.unlock();
    update();
}

void VncViewerWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    
    m_framebufferMutex.lock();
    QImage framebufferCopy = m_framebuffer.copy();
    m_framebufferMutex.unlock();
    
    if (framebufferCopy.isNull()) {
        painter.fillRect(rect(), Qt::black);
        painter.setPen(Qt::white);
        painter.drawText(rect(), Qt::AlignCenter, "Connecting...");
        return;
    }

    painter.drawImage(rect(), framebufferCopy, framebufferCopy.rect());
}

void VncViewerWidget::resizeEvent(QResizeEvent* event)
{
    Q_UNUSED(event);
}

void VncViewerWidget::closeEvent(QCloseEvent* event)
{
    event->ignore();
}

void VncViewerWidget::takeScreenshot()
{
    m_framebufferMutex.lock();
    QImage framebufferCopy = m_framebuffer.copy();
    m_framebufferMutex.unlock();
    
    if (framebufferCopy.isNull()) {
        return;
    }

    QString fileName = QString("broadcast_screenshot_%1.png")
        .arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
    
    QString filePath = QFileDialog::getSaveFileName(this, "Save Screenshot", fileName, "PNG Images (*.png)");
    
    if (!filePath.isEmpty()) {
        framebufferCopy.save(filePath);
    }
}

void VncViewerWidget::zoomIn()
{
    m_zoomFactor += 0.25;
    update();
}

void VncViewerWidget::zoomOut()
{
    m_zoomFactor = qMax(0.25, m_zoomFactor - 0.25);
    update();
}

void VncViewerWidget::zoomOriginal()
{
    m_zoomFactor = 1.0;
    update();
}

void VncViewerWidget::zoomFit()
{
    m_framebufferMutex.lock();
    QImage framebufferCopy = m_framebuffer.copy();
    m_framebufferMutex.unlock();
    
    if (framebufferCopy.isNull()) {
        return;
    }
    
    double scaleX = (double)width() / framebufferCopy.width();
    double scaleY = (double)height() / framebufferCopy.height();
    m_zoomFactor = qMin(scaleX, scaleY);
    update();
}