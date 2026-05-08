# 两步验证机制设计文档

## 概述

学生端连接教师端采用两步验证机制：
1. **第一步（口令验证）**：学生输入服务器IP、端口和口令，与教师端建立SSL连接并验证口令
2. **第二步（身份签到）**：口令验证成功后，选择学生身份进行签到，验证班级码、学生ID和姓名

## 消息协议

### 1. AUTH_REQUEST（口令验证请求）

学生端 → 教师端

```json
{
  "type": "AUTH_REQUEST",
  "timestamp": 1234567890,
  "data": {
    "password": "teacher_password"
  }
}
```

### 2. AUTH_RESPONSE（口令验证响应）

教师端 → 学生端

```json
{
  "type": "AUTH_RESPONSE",
  "timestamp": 1234567890,
  "data": {
    "success": true,
    "reason": "Password verified",
    "sessionToken": "abc123xyz"
  }
}
```

### 3. SIGN_IN_REQUEST（签到请求）

学生端 → 教师端

```json
{
  "type": "SIGN_IN_REQUEST",
  "timestamp": 1234567890,
  "data": {
    "sessionToken": "abc123xyz",
    "classCode": "202310",
    "studentId": "2023401009",
    "studentName": "张三"
  }
}
```

### 4. SIGN_IN_RESPONSE（签到响应）

教师端 → 学生端

```json
{
  "type": "SIGN_IN_RESPONSE",
  "timestamp": 1234567890,
  "data": {
    "success": true,
    "reason": "Sign in successful",
    "clientId": "2023401009",
    "className": "2023级10班"
  }
}
```

### 5. HEARTBEAT（心跳）

双向

```json
{
  "type": "HEARTBEAT",
  "timestamp": 1234567890,
  "data": {}
}
```

### 6. DISCONNECT（断开连接）

双向

```json
{
  "type": "DISCONNECT",
  "timestamp": 1234567890,
  "data": {
    "reason": "Client disconnected"
  }
}
```

## 学生端状态机

### 状态定义

| 状态 | 名称 | 说明 |
|------|------|------|
| CS0 | DISCONNECTED | 未连接状态 |
| CS1 | CONNECTING | 正在连接到服务器 |
| CS2 | SSL_HANDSHAKE | SSL握手阶段 |
| CS3 | AUTHENTICATING | 口令验证阶段 |
| CS4 | AUTHENTICATED | 口令验证成功，等待签到 |
| CS5 | SIGNING_IN | 签到阶段 |
| CS6 | CONNECTED | 已连接并签到成功 |
| CS7 | ERROR | 错误状态 |

### 状态转换

```
CS0 (DISCONNECTED)
    ↓ connectToServer()
    ↓
CS1 (CONNECTING)
    ↓ socket connected
    ↓
CS2 (SSL_HANDSHAKE)
    ↓ encrypted
    ↓
CS3 (AUTHENTICATING)
    ↓ send AUTH_REQUEST
    ↓ AUTH_RESPONSE success
    ↓
CS4 (AUTHENTICATED)
    ↓ signIn()
    ↓
CS5 (SIGNING_IN)
    ↓ send SIGN_IN_REQUEST
    ↓ SIGN_IN_RESPONSE success
    ↓
CS6 (CONNECTED)
    ↓ heartbeat timeout / disconnect()
    ↓
CS0 (DISCONNECTED)
```

## 教师端状态机

### 状态定义

| 状态 | 名称 | 说明 |
|------|------|------|
| TS0 | STOPPED | 服务器未启动 |
| TS1 | STARTING | 服务器启动中 |
| TS2 | RUNNING | 服务器运行中 |
| TS3 | CLIENT_CONNECTING | 客户端正在连接 |
| TS4 | CLIENT_AUTHENTICATING | 客户端口令验证中 |
| TS5 | CLIENT_AUTHENTICATED | 客户端口令验证成功 |
| TS6 | CLIENT_SIGNED_IN | 客户端已签到 |

### 状态转换

```
TS0 (STOPPED)
    ↓ startServer()
    ↓
TS1 (STARTING)
    ↓ server started
    ↓
TS2 (RUNNING)
    ↓ client connected
    ↓
TS3 (CLIENT_CONNECTING)
    ↓ SSL handshake complete
    ↓
TS4 (CLIENT_AUTHENTICATING)
    ↓ AUTH_REQUEST received
    ↓ password verified
    ↓
TS5 (CLIENT_AUTHENTICATED)
    ↓ SIGN_IN_REQUEST received
    ↓ identity verified
    ↓
TS6 (CLIENT_SIGNED_IN)
    ↓ heartbeat timeout / client disconnected
    ↓
TS2 (RUNNING)
```

## 数据存储格式

### 学生端配置文件 (StudentConfig.ini)

```ini
[LastIdentity]
classCode=202310
studentId=2023401009
studentName=张三

[Identities]
0/grade=2023
0/class=10
0/studentId=2023401009
0/studentName=张三
```

### 教师端数据库

学生信息表结构：
- id (INTEGER PRIMARY KEY)
- group_name (TEXT)
- class_name (TEXT)
- class_code (TEXT) - 4+2格式
- student_id (TEXT)
- student_name (TEXT)

## 验证逻辑

### 口令验证逻辑

教师端收到 AUTH_REQUEST 时：
1. 检查口令是否与启动服务器时设置的口令匹配
2. 如果匹配，生成会话令牌（sessionToken）
3. 返回成功响应，包含会话令牌
4. 如果不匹配，返回失败响应

### 身份签到验证逻辑

教师端收到 SIGN_IN_REQUEST 时：
1. 验证会话令牌是否有效
2. 在数据库中查找对应的班级（classCode）
3. 在该班级中查找学生（studentId + studentName）
4. 如果全部匹配，返回成功响应
5. 如果不匹配，返回失败响应

## 心跳机制

- **间隔**：10秒
- **超时**：30秒未收到心跳则断开连接
- **方向**：学生端定期发送心跳给教师端

## 安全机制

1. **SSL加密**：所有通信采用TLS 1.3加密
2. **口令验证**：连接必须提供正确的口令
3. **身份验证**：学生必须是教师端记录的在册学生
4. **会话令牌**：口令验证成功后生成一次性会话令牌
5. **心跳超时**：自动断开无响应的连接