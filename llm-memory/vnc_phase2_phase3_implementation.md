# VNC Phase 2 & Phase 3 实现计划

## 概述
本文档详细描述教师端广播功能（Phase 2）和学生端接收广播功能（Phase 3）的具体实现方案。

---

## Phase 2：教师端广播功能

### 2.1 创建 VncServerManager

**文件位置**: `Teacher/inc/vnc/vnc_server_manager.h`
**功能**: 管理 VNC 服务端，处理端口分配、SSL 加密、屏幕捕获

```cpp
class VncServerManager : public QObject {
    Q_OBJECT
public:
    enum class ServerMode {
        BroadcastOnly,    // 只读模式（教师广播）
        RemoteControl     // 控制模式
    };
    
    VncServerManager(QObject* parent = nullptr);
    ~VncServerManager();
    
    bool startServer(ServerMode mode, const QString& password);
    void stopServer();
    int getPort() const;
    bool isRunning() const;
    
signals:
    void serverStarted(int port);
    void serverStopped();
    void errorOccurred(const QString& message);
    
private:
    void captureScreen();
    void handleClientConnection();
    
    int m_port;
    ServerMode m_mode;
    QString m_password;
    bool m_running;
    // libvncserver 相关成员
    rfbScreenInfo* m_rfbScreen;
};
```

### 2.2 创建 BroadcastController

**文件位置**: `Teacher/inc/vnc/broadcast_controller.h`
**功能**: 管理广播状态，协调 VNC 服务和消息分发

```cpp
class BroadcastController : public QObject {
    Q_OBJECT
public:
    explicit BroadcastController(QObject* parent = nullptr);
    ~BroadcastController();
    
    bool startBroadcast();
    void stopBroadcast();
    bool isBroadcasting() const;
    
signals:
    void broadcastStarted(const QString& ip, int port, const QString& password);
    void broadcastStopped();
    
private slots:
    void onServerStarted(int port);
    void onServerStopped();
    void sendBroadcastStartMessage();
    void sendBroadcastStopMessage();
    
private:
    VncServerManager* m_vncServer;
    bool m_isBroadcasting;
};
```

### 2.3 在 Control Panel 添加广播按钮

**修改文件**: 
- `Teacher/src/widget/student_viewer/student_viewer.cpp`
- 对应的 `.ui` 文件

**UI 设计**:
| 按钮 | 功能 | 状态切换 |
|------|------|----------|
| 广播教师屏幕 | 启动/停止广播 | 按下=广播中，弹起=停止 |

### 2.4 消息类型定义

**新增消息**:
| 消息类型 | 方向 | 数据结构 |
|----------|------|----------|
| `VNC_BROADCAST_START` | S→C | `{vnc_ip, vnc_port, password, is_teacher}` |
| `VNC_BROADCAST_STOP` | S→C | `{}` |

---

## Phase 3：学生端接收广播

### 3.1 创建 VncViewerWidget

**文件位置**: `Student/inc/vnc/vnc_viewer_widget.h`
**功能**: VNC 客户端查看器，嵌入 MDI 窗口

```cpp
class VncViewerWidget : public QWidget {
    Q_OBJECT
public:
    explicit VncViewerWidget(QWidget* parent = nullptr);
    ~VncViewerWidget();
    
    bool connectToServer(const QString& host, int port, const QString& password);
    void disconnectFromServer();
    void takeScreenshot();
    void zoomIn();
    void zoomOut();
    void zoomOriginal();
    void zoomFit();
    
signals:
    void connected();
    void disconnected();
    void connectionError(const QString& message);
    
private slots:
    void onFramebufferUpdate();
    void updateDisplay();
    
private:
    // libvncclient 相关成员
    rfbClient* m_rfbClient;
    QImage m_framebuffer;
    double m_zoomFactor;
    bool m_connected;
};
```

### 3.2 创建 BroadcastReceiver

**文件位置**: `Student/inc/vnc/broadcast_receiver.h`
**功能**: 处理广播消息，管理广播窗口

```cpp
class BroadcastReceiver : public QObject {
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
    VncViewerWidget* m_viewerWidget;
    bool m_isReceiving;
};
```

### 3.3 学生端 BroadCast 菜单

**菜单结构**:
```
Activity
    └── (分隔线)
BroadCast
    ├── 截屏
    ├── 缩放
    │   ├── 放大
    │   ├── 缩小
    │   ├── 原尺寸
    │   └── 适合屏幕
```

---

## 代码实现顺序

### 第一步：更新 CMakeLists.txt

```cmake
# 添加 libvncserver 子目录
add_subdirectory(Lib/libvncserver)

# 教师端链接
target_link_libraries(ClassLANTeacher PRIVATE
    libvncserver
    libvncclient
)

# 学生端链接
target_link_libraries(ClassLANStudent PRIVATE
    libvncclient
)
```

### 第二步：实现 VncServerManager（教师端）

### 第三步：实现 BroadcastController（教师端）

### 第四步：添加广播按钮到 Control Panel

### 第五步：实现 VncViewerWidget（学生端）

### 第六步：实现 BroadcastReceiver（学生端）

### 第七步：添加 BroadCast 菜单

---

## 参考 Veyon 实现要点

| 组件 | Veyon 参考 | ClassLAN 实现 |
|------|-----------|--------------|
| VNC Server | `VncServerProtocol` | `VncServerManager` |
| VNC Viewer | `VncViewWidget` | `VncViewerWidget` |
| 屏幕捕获 | `Screenshot` | 复用 Qt 截图 API |
| 消息协议 | `VariantArrayMessage` | 复用现有 JSON 消息 |

---

## 安全考虑

1. **SSL 加密**: VNC 连接通过 SSL 包装
2. **口令管理**: 广播口令使用上课口令（截断处理）
3. **访问控制**: 教师端自动获得所有权限

---

**文档版本**: v1.0  
**创建日期**: 2026-05-13