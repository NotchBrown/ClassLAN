# ClassLAN 通信状态机设计

## 1. 概述

本文档定义了 ClassLAN 系统中教师端与学生端之间的通信协议状态机设计。系统采用 SSL + 口令双重认证机制，确保连接安全性。

## 2. 状态机架构

### 2.1 教师端状态机（Teacher Server State Machine）

| 状态 | 名称 | 描述 |
|:---:|:-----|:-----|
| SS0 | STOPPED | 服务器未启动 |
| SS1 | STARTING | 服务器正在启动（加载SSL证书、绑定端口） |
| SS2 | WAITING | 服务器已启动，等待客户端连接 |
| SS3 | AUTHENTICATING | 正在验证客户端身份 |
| SS4 | CONNECTED | 客户端已成功认证并建立连接 |
| SS5 | ERROR | 发生错误 |

#### 教师端状态转换图

```
SS0_STOPPED ──[startServer()]──> SS1_STARTING
     ^                                 │
     │                        [SSL证书加载成功]
     │                        [端口绑定成功]
     │                                 │
     │                        [启动心跳定时器]
     │                                 ▼
     │                        SS2_WAITING
     │                            │   │
     │                            │   [新连接到达]
     │                            │   ▼
     │                            │   SS3_AUTHENTICATING
     │                            │       │
     │                            │   [密码验证成功]   [验证失败]
     │                            │       │              │
     │                            │       ▼              │
     │                            │   等待SignIn         │
     │                            │       │
     │                            │   [SignIn成功]
     │                            │       ▼
     │                            │   SS4_CONNECTED───────┘
     │                            │       │
     │                            │   [心跳超时]   [客户端断开]
     │                            └───────┴───────────────┘
                                    │
                          [stopServer()]
                                    ▼
                              SS0_STOPPED
```

### 2.2 学生端状态机（Student Client State Machine）

| 状态 | 名称 | 描述 |
|:---:|:-----|:-----|
| CS0 | DISCONNECTED | 未连接状态 |
| CS1 | CONNECTING | 正在连接到服务器 |
| CS2 | SSL_HANDSHAKE | SSL握手阶段 |
| CS3 | AUTHENTICATING | 正在进行密码认证 |
| CS4 | AUTHENTICATED | 密码验证成功，等待SignIn |
| CS5 | SIGNING_IN | 正在进行学生身份签到 |
| CS6 | CONNECTED | 已成功连接并认证 |
| CS7 | ERROR | 连接或认证失败 |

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
     │                                   CS4_AUTHENTICATED────────┘
     │                                            │
     │                              [用户选择身份，调用signIn()]
     │                                            ▼
     │                                   CS5_SIGNING_IN
     │                                            │
     │                              [SIGN_IN_RESPONSE成功]   [SIGN_IN_RESPONSE失败]
     │                                            │              │
     │                                            ▼              │
     │                                   CS6_CONNECTED───────────┘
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
| AUTH_REQUEST | Client → Server | 客户端发送密码认证请求 |
| AUTH_RESPONSE | Server → Client | 服务器返回密码认证结果 |
| SIGN_IN_REQUEST | Client → Server | 客户端发送学生身份签到请求 |
| SIGN_IN_RESPONSE | Server → Client | 服务器返回签到结果 |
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
    "password": "string"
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
    "sessionToken": "string (成功时)",
    "reason": "string (失败时)"
  }
}
```

#### SIGN_IN_REQUEST

```json
{
  "type": "SIGN_IN_REQUEST",
  "timestamp": 1234567890,
  "data": {
    "sessionToken": "string",
    "classCode": "string",
    "studentId": "string",
    "studentName": "string"
  }
}
```

#### SIGN_IN_RESPONSE

```json
{
  "type": "SIGN_IN_RESPONSE",
  "timestamp": 1234567890,
  "data": {
    "success": true|false,
    "clientId": "string (成功时)",
    "className": "string (成功时)",
    "reason": "string (失败时)"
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
学生端                               教师端
   │                                   │
   │───[1. TCP连接]───────────────────>│
   │                                   │
   │<──[2. TCP连接建立]────────────────│
   │                                   │
   │───[3. SSL握手]────────────────────>│
   │                                   │
   │<──[4. SSL连接建立]─────────────────│
   │                                   │
   │───[5. AUTH_REQUEST]────────────────>│
   │       (password)                  │
   │                                   │
   │                    [6. 验证密码]  │
   │                                   │
   │<──[7. AUTH_RESPONSE]───────────────│
   │       (success, sessionToken)    │
   │                                   │
   │───[8. SIGN_IN_REQUEST]────────────>│
   │       (sessionToken, classCode,  │
   │        studentId, studentName)   │
   │                                   │
   │                    [9. 验证SessionToken]
   │                    [10. 验证班级]
   │                    [11. 验证学生信息]
   │                                   │
   │<──[12. SIGN_IN_RESPONSE]──────────│
   │       (success, clientId)         │
   │                                   │
   │───[13. HEARTBEAT]─────────────────>│ (首次心跳)
   │                                   │
   │<──[14. HEARTBEAT]─────────────────│ (响应)
   │                                   │
   │         ↓ 持续心跳周期 ↓          │
   │                                   │
```

### 4.1 身份验证规则

1. **密码验证**：学生端发送的密码必须与教师端启动时设置的密码完全匹配
2. **SessionToken验证**：SIGN_IN_REQUEST必须包含从AUTH_RESPONSE中获得的sessionToken
3. **班级验证**：根据学生端发送的classCode查找对应的班级
4. **学生信息验证**：在对应班级中查找学生ID和姓名是否匹配

### 4.2 验证失败原因

| 原因 | 描述 |
|:-----|:-----|
| Invalid password | 密码不正确 |
| Invalid session token | SessionToken无效 |
| Class not found | 班级未找到 |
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
   │───[每10秒] HEARTBEAT──────────────>│
   │                                   │
   │<───HEARTBEAT响应───────────────────│
   │                                   │
   │                                   │
   │         [30秒无心跳]              │
   │                                   │<── 断开连接
   │                                   │
```

## 6. 断连机制

### 6.1 客户端主动断开

```
学生端                               教师端
   │                                   │
   │───DISCONNECT─────────────────────>│
   │                                   │
   │<──DISCONNECT──────────────────────│
   │                                   │
   │───[关闭socket]────────────────────│
   │                                   │<──[从客户端列表移除]
```

### 6.2 服务器主动断开

```
教师端                               学生端
   │                                   │
   │───DISCONNECT─────────────────────>│
   │                                   │
   │<──DISCONNECT──────────────────────│
   │                                   │
   │<──[关闭socket]────────────────────│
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

bool startServer(int port, const QString &password, const QString &groupName);
void stopServer();
ServerState getState() const;
QString getStateString() const;

// 信号
void stateChanged(ServerState state);
void clientConnected(const QString &clientId, const QString &studentId, const QString &studentName);
void clientDisconnected(const QString &clientId, const QString &studentId);
void authenticationFailed(const QString &clientId, const QString &reason);
void heartbeatTimeout(const QString &clientId, const QString &studentId);
void studentHandStateChanged(const QString &clientId, const QString &studentId, const QString &studentName, bool raised);
void studentIgnoredChanged(const QString &clientId, const QString &studentId, bool ignored);
void chatMessageReceived(const QString &from, const QString &message);
```

### 8.2 学生端 ClassClient

```cpp
enum class ClientState {
  CS0_DISCONNECTED,
  CS1_CONNECTING,
  CS2_SSL_HANDSHAKE,
  CS3_AUTHENTICATING,
  CS4_AUTHENTICATED,
  CS5_SIGNING_IN,
  CS6_CONNECTED,
  CS7_ERROR
};

bool connectToServer(const QString &host, int port, const QString &password);
bool signIn(const StudentIdentity &identity);
void disconnect();
ClientState getState() const;

// 信号
void stateChanged(int state);
void connected(const QString &sessionToken);
void connectionFailed(const QString &reason);
void authSuccess(const QString &sessionToken);
void authFailed(const QString &reason);
void signInSuccess(const QString &clientId, const QString &className);
void signInFailed(const QString &reason);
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
  QString clientId;         // 客户端标识（UUID）
  QString studentId;        // 学生学号
  QString studentName;      // 学生姓名
  QString classCode;        // 班级代码
  QString sessionToken;     // 会话令牌
  qint64 lastHeartbeat;     // 最后心跳时间戳
  bool authenticated;       // 是否已通过密码验证
  bool signedIn;            // 是否已完成身份签到
  bool ignored;             // 是否已被忽略（软封禁）
  bool handRaised;          // 是否举手
};
```
