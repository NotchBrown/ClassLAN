# ClassLAN 网络安全问题分析报告

## 概述

本报告分析了 ClassLAN 项目中 Student 和 Teacher 端的网络通信实现，识别出多个严重的安全漏洞，特别是与中间人攻击（Man-in-the-Middle, MitM）相关的风险。

---

## 一、中间人攻击风险分析

### 1.1 明文传输漏洞（高危）

**问题描述**：所有网络通信均使用纯 TCP 连接，未采用 SSL/TLS 加密。

**代码位置**：
- `Student/src/client/class_client.cpp:55` - `m_socket.connectToHost(host, port)`
- `Teacher/src/server/class_server.cpp:30` - `m_server.listen(QHostAddress::Any, port)`

**风险等级**：高危

**攻击场景**：
```
┌─────────────┐       ┌──────────────┐       ┌─────────────┐
│  Student    │───────│  攻击者      │───────│   Teacher   │
│  (客户端)   │───────│ (中间人)      │───────│   (服务端)  │
└─────────────┘       └──────────────┘       └─────────────┘
        │                    │                    │
        └────────────────────┼────────────────────┘
                             ▼
                    攻击者可截获/篡改所有流量
```

**影响**：
- 攻击者可窃取登录凭证（密码）
- 攻击者可伪造教师/学生消息
- 攻击者可修改聊天内容
- 攻击者可冒充合法用户

---

### 1.2 密码明文传输（高危）

**问题描述**：认证密码以明文形式在网络中传输。

**代码位置**：
- `Student/src/client/class_client.cpp:374-376`：
```cpp
QJsonObject authData;
authData["password"] = m_password;
sendMessage("AUTH_REQUEST", authData);
```

- `Student/src/client/class_client.cpp:70-80` - SIGN_IN_REQUEST 中同样传输密码

**风险等级**：高危

**攻击示例**：攻击者可轻易截获如下明文数据：
```json
{"type":"AUTH_REQUEST","timestamp":1234567890,"data":{"password":"123456"}}
```

---

### 1.3 会话令牌无签名保护（中危）

**问题描述**：会话令牌（sessionToken）使用 UUID 生成，未进行签名或加密。

**代码位置**：
- `Teacher/src/server/class_server.cpp:271`：
```cpp
QString sessionToken = QUuid::createUuid().toString().remove("{").remove("}").remove("-");
```

**风险等级**：中危

**风险**：
- 虽然 UUID 随机性较高，但缺乏完整性保护
- 攻击者若截获令牌，可直接重用（会话劫持）

---

### 1.4 缺乏消息完整性验证（中危）

**问题描述**：所有消息未使用消息认证码（MAC）或数字签名进行完整性验证。

**代码位置**：
- `Student/src/client/class_client.cpp:353-368` - 发送消息无签名
- `Teacher/src/server/class_server.cpp:412-427` - 发送响应无签名

**风险等级**：中危

**攻击场景**：攻击者可篡改消息内容而不被检测到。

---

### 1.5 缺乏服务器身份验证（高危）

**问题描述**：客户端连接时未验证服务器身份。

**代码位置**：
- `Student/src/client/class_client.cpp:25-59` - 直接连接，无证书验证

**风险等级**：高危

**攻击场景**：攻击者可伪造 Teacher 服务器，诱骗 Student 客户端连接。

---

### 1.6 学生密码存储方式（中危）

**问题描述**：根据代码逻辑推断，学生密码可能以明文或弱哈希方式存储。

**代码位置**：
- `Teacher/src/server/class_server.cpp:366-372`：
```cpp
for (const teacher::StudentRecord &student : students) {
    if (student.studentId == studentId && student.name == studentName) {
        studentFound = true;
        passwordMatch = (student.password == password);
        break;
    }
}
```

**风险等级**：中危

**问题分析**：直接使用 `==` 比较密码，暗示密码可能以明文或可逆加密方式存储。

---

## 二、安全问题汇总表

| 编号 | 问题类型 | 风险等级 | 影响范围 |
|:---:|----------|:-------:|----------|
| S001 | 明文TCP传输 | 高危 | 所有通信数据 |
| S002 | 密码明文传输 | 高危 | 认证密码 |
| S003 | 无服务器身份验证 | 高危 | 客户端连接 |
| S004 | 会话令牌无签名 | 中危 | 会话安全性 |
| S005 | 缺乏消息完整性验证 | 中危 | 消息真实性 |
| S006 | 密码存储方式不明 | 中危 | 数据存储 |

---

## 三、修复建议

### 3.1 实施 SSL/TLS 加密

**方案**：将普通 TCP 连接升级为 TLS 连接。

**客户端修改**（Student）：
```cpp
// 使用 QSslSocket 替代 QTcpSocket
QSslSocket *socket = new QSslSocket(this);
socket->connectToHostEncrypted(host, port);
socket->setPeerVerifyMode(QSslSocket::VerifyPeer);
socket->addCaCertificates("ca.pem"); // 加载CA证书
```

**服务端修改**（Teacher）：
```cpp
// 配置 TLS
QSslConfiguration sslConfig;
sslConfig.setLocalCertificate("server.crt");
sslConfig.setPrivateKey("server.key");
server->setSslConfiguration(sslConfig);
```

### 3.2 使用安全的密码哈希存储

**方案**：使用 bcrypt 或 Argon2 进行密码哈希。

```cpp
// 存储时
QByteArray hash = bcrypt.hash(password, 12); // 12轮成本因子

// 验证时
bool isValid = bcrypt.verify(password, storedHash);
```

### 3.3 添加消息认证码（MAC）

**方案**：使用 HMAC-SHA256 对消息进行签名。

```cpp
// 发送端
QByteArray hmac = HMAC::sha256(message, secretKey);
message.append(hmac);

// 接收端
QByteArray receivedHmac = message.right(32);
QByteArray data = message.left(message.size() - 32);
QByteArray computedHmac = HMAC::sha256(data, secretKey);
if (receivedHmac != computedHmac) {
    // 消息被篡改，拒绝处理
}
```

### 3.4 实施证书固定（Certificate Pinning）

**方案**：客户端预先存储服务端证书指纹，连接时验证。

```cpp
// 客户端验证服务器证书
void onSslErrors(const QList<QSslError> &errors) {
    QSslCertificate cert = socket->peerCertificate();
    QByteArray fingerprint = cert.digest(QCryptographicHash::Sha256);
    if (fingerprint != expectedFingerprint) {
        socket->abort();
        emit error("Certificate verification failed");
    }
}
```

---

## 四、修复优先级建议

| 优先级 | 修复项 | 原因 |
|:-----:|--------|------|
| P0 | SSL/TLS 加密 | 解决核心的中间人攻击风险 |
| P1 | 证书验证 | 防止服务器伪造 |
| P2 | 消息完整性验证 | 防止消息篡改 |
| P3 | 密码哈希存储 | 保护存储的密码 |
| P4 | 会话令牌签名 | 增强会话安全性 |

---

## 五、结论

当前 ClassLAN 的网络通信实现存在严重的安全漏洞，特别是：
1. **缺乏加密**导致所有数据可被窃听
2. **密码明文传输**直接暴露用户凭证
3. **无身份验证**无法确保通信方真实性

建议立即实施 SSL/TLS 加密作为首要修复措施，以防止中间人攻击和数据泄露。

---

**文档版本**：v1.0  
**生成日期**：2026-05-11  
**分析范围**：Student 客户端 + Teacher 服务端网络通信模块