# ClassLAN 通信状态机设计

## 1. 概述

本文档定义了 ClassLAN 系统中教师端与学生端之间的通信协议状态机设计。系统采用 SSL + 口令双重认证机制，确保连接安全性。

## 2. 状态机架构

### 2.1 教师端状态机（Teacher Server State Machine）

| 状态 | 名称 | 描述 |
|:---:|:-----|:-----|
| TS0 | STOPPED | 服务器未启动 |
| TS1 | STARTING | 服务器正在启动（加载SSL证书、绑定端口） |
| TS2 | WAITING | 服务器已启动，等待客户端连接 |
| TS3 | AUTHENTICATING | 正在验证客户端身份 |
| TS4 | CONNECTED | 客户端已成功认证并建立连接 |
| TS5 | ERROR | 发生错误 |

#### 教师端状态转换图

```
TS0_STOPPED ──[startServer()]──> TS1_STARTING
     ^                                 │
     │                        [SSL证书加载成功]
     │                        [端口绑定成功]
     │                                 │
     │                        [启动心跳定时器]
     │                                 ▼
     │                        TS2_WAITING
     │                            │   │
     │                            │   [新连接到达]
     │                            │   ▼
     │                            │   TS3_AUTHENTICATING
     │                            │       │
     │                            │   [认证成功]    [认证失败]
     │                            │       │           │
     │                            │       ▼           │
     │                            │   TS4_CONNECTED───┘
     │                            │       │
     │                            │   [心跳超时]   [客户端断开]
     │                            │       │           │
     │                            └───────┴───────────┘
                                    │
                          [stopServer()]
                                    ▼
                              TS0_STOPPED
```

### 2.2 学生端状态机（Student Client State Machine）

| 状态 | 名称 | 描述 |
|:---:|:-----|:-----|
| CS0 | DISCONNECTED | 未连接状态 |
| CS1 | CONNECTING | 正在连接到服务器 |
| CS2 | SSL_HANDSHAKE | SSL握手阶段 |
| CS3 | AUTHENTICATING | 正在进行身份验证 |
| CS4 | CONNECTED | 已成功连接并认证 |
| CS5 | ERROR | 连接或认证失败 |

#### 学生端状态转换图

```
CS0_DISCONNECTED ──[connectToServer()]──> CS1_CONNECTING
     ^                                            │
     │                                   [TCP连接成功]
     │                                            ▼
     │                                   CS2_SSL_HANDSHAKE
     │                                            │
     │                                   [SSL握手成功]
     │                                            ▼
     │                                   CS3_AUTHENTICATING
     │                                            │
     │                                   [发送AUTH_REQUEST]
     │                                            │
     │                              [AUTH_RESPONSE成功]   [AUTH_RESPONSE失败]
     │                                            │              │
     │                                            ▼              │
     │                                   CS4_CONNECTED───────────┘
     │                                            │
     │                                   [启动心跳定时器]
     │                                            │
     │                              [心跳超时]   [disconnect()]   [服务器断开]
     │                                            │
     └────────────────────────────────────────────┘
```

## 3. 消息协议

### 3.1 消息格式

所有消息采用 JSON 格式传输：

```json
{
  "type": "MESSAGE_TYPE",
  "timestamp": 1234567890,
  "data": { ... }
}
```

### 3.2 消息类型

| 消息类型 | 方向 | 描述 |
|:--------|:----:|:-----|
| AUTH_REQUEST | Client → Server | 客户端发送身份认证请求 |
| AUTH_RESPONSE | Server → Client | 服务器返回认证结果 |
| HEARTBEAT | Bidirectional | 心跳消息 |
| DISCONNECT | Bidirectional | 主动断开连接 |
| ERROR | Server → Client | 错误消息 |

### 3.3 消息详细定义

#### AUTH_REQUEST

```json
{
  "type": "AUTH_REQUEST",
  "timestamp": 1234567890,
  "data": {
    "password": "string",
    "studentId": "string",
    "studentName": "string",
    "classCode": "string"
  }
}
```

#### AUTH_RESPONSE

```json
{
  "type": "AUTH_RESPONSE",
  "timestamp": 1234567890,
  "data": {
    "success": true|false,
    "reason": "string (仅失败时)",
    "clientId": "string (仅成功时)"
  }
}
```

#### HEARTBEAT

```json
{
  "type": "HEARTBEAT",
  "timestamp": 1234567890,
  "data": {}
}
```

#### DISCONNECT

```json
{
  "type": "DISCONNECT",
  "timestamp": 1234567890,
  "data": {}
}
```

## 4. 身份验证流程

```
学生端                              教师端
   │                                   │
   │───(1) TCP连接请求────────────────>│
   │                                   │
   │<──(2) TCP连接建立─────────────────│
   │                                   │
   │───(3) SSL握手────────────────────>│
   │                                   │
   │<──(4) SSL连接建立─────────────────│
   │                                   │
   │───(5) AUTH_REQUEST────────────────>│
   │      (password, studentId,        │
   │       studentName, classCode)      │
   │                                   │
   │                    (6) 验证口令是否正确
   │                                   │
   │                    (7) 根据classCode查找班级
   │                                   │
   │                    (8) 在班级中验证学生信息
   │                                   │
   │<──(9) AUTH_RESPONSE───────────────│
   │      (success, clientId)          │
   │                                   │
   │───(10) HEARTBEAT─────────────────>│ (首次心跳)
   │                                   │
   │<──(11) HEARTBEAT──────────────────│ (响应)
   │                                   │
   │         ↓ 持续心跳周期 ↓          │
   │                                   │
```

### 4.1 身份验证规则

1. **口令验证**：学生端发送的口令必须与教师端启动时设置的口令完全匹配
2. **班级验证**：根据学生端发送的 classCode（4+2格式）查找对应的班级
3. **学生信息验证**：在对应班级中查找学生ID和姓名是否匹配

### 4.2 验证失败原因

| 原因 | 描述 |
|:-----|:-----|
| Invalid password | 口令不正确 |
| Student not found in class | 学生信息在班级中未找到 |
| Server error | 服务器内部错误 |

## 5. 心跳机制

### 5.1 心跳参数

| 参数 | 值 | 说明 |
|:-----|:---|:-----|
| 心跳间隔 | 10秒 | 客户端每10秒发送一次心跳 |
| 超时时间 | 30秒 | 服务器超过30秒未收到心跳则断开连接 |
| 连接超时 | 15秒 | 客户端连接超时时间 |

### 5.2 心跳流程

```
客户端                              服务器
   │                                   │
   │───[每10秒] HEARTBEAT────────────>│
   │                                   │
   │<───HEARTBEAT响应─────────────────│
   │                                   │
   │                                   │
   │         [30秒无心跳]              │
   │                                   │<── 断开连接
   │                                   │
```

## 6. 断连机制

### 6.1 客户端主动断开

```
学生端                              教师端
   │                                   │
   │───DISCONNECT────────────────────>│
   │                                   │
   │<──DISCONNECT─────────────────────│
   │                                   │
   │───[关闭socket]───────────────────│
   │                                   │<──[从客户端列表移除]
```

### 6.2 服务器主动断开

```
教师端                              学生端
   │                                   │
   │───DISCONNECT────────────────────>│
   │                                   │
   │<──DISCONNECT─────────────────────│
   │                                   │
   │<──[关闭socket]───────────────────│
   │                                   │───[触发disconnected信号]
```

### 6.3 异常断开

当发生网络异常、心跳超时等情况时，双方应：
1. 检测 socket 错误或超时
2. 清理资源
3. 转换到 DISCONNECTED 状态
4. 触发相应的信号通知上层

## 7. SSL 加密机制

### 7.1 证书管理

- 优先从 `cert.pem` 和 `key.pem` 文件加载 SSL 证书
- 如果证书文件不存在，自动生成自签名证书
- 证书有效期：365天
- 加密算法：RSA 2048位

### 7.2 安全配置

- 使用 TLS 1.3 协议
- 支持的加密套件：AES-256-GCM
- 忽略自签名证书错误（仅限内网环境）

## 8. 状态机接口

### 8.1 教师端 ClassServer

```cpp
enum class ServerState {
  SS0_STOPPED,
  SS1_STARTING,
  SS2_WAITING,
  SS3_AUTHENTICATING,
  SS4_CONNECTED,
  SS5_ERROR
};

// 信号
void stateChanged(ServerState state);
void clientConnected(const QString &clientId);
void clientDisconnected(const QString &clientId);
void authenticationFailed(const QString &clientId, const QString &reason);
void heartbeatTimeout(const QString &clientId);
```

### 8.2 学生端 ClassClient

```cpp
enum class ClientState {
  CS0_DISCONNECTED,
  CS1_CONNECTING,
  CS2_SSL_HANDSHAKE,
  CS3_AUTHENTICATING,
  CS4_CONNECTED,
  CS5_ERROR
};

// 信号
void stateChanged(ClientState state);
void connectionEstablished(const QString &clientId);
void connectionFailed(const QString &reason);
void disconnected();
void heartbeatTimeout();
```

## 9. 数据结构

### 9.1 学生身份信息

```cpp
struct StudentIdentity {
  QString classCode;   // 班级代码（4+2格式）
  QString studentId;   // 学生学号
  QString studentName; // 学生姓名
};
```

### 9.2 客户端信息（服务器端）

```cpp
struct ClientInfo {
  QSslSocket *socket;       // 连接套接字
  QString clientId;         // 客户端标识
  QString studentId;        // 学生学号
  QString studentName;      // 学生姓名
  QString classCode;        // 班级代码
  qint64 lastHeartbeat;     // 最后心跳时间戳
  bool authenticated;       // 是否已认证
};
```