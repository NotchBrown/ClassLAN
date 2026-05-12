# 协议变更说明（近期改动）

日期：2026-05-09
作者：自动化助手

概述：记录近期在 Teacher/Student 端的消息协议相关改动，供实现者与测试人员参考。

1) HEARTBEAT
- 方向：Student -> Server
- 字段：`data.handRaised` (bool) — 学生当前是否举手。
- 行为：学生在本地 `setHandRaised()` 时会立刻发送一次 HEARTBEAT（以便教师端快速看到变化）。服务器仍以 HEARTBEAT 接收手势状态更新。示例：

```json
{
  "type": "HEARTBEAT",
  "timestamp": 1680000000,
  "data": { "handRaised": true }
}
```

2) SET_HAND
- 方向：Server -> Student
- 语义：教师指令客户端设置手部状态（用于教师在 UI 上清除学生举手等）。
- 数据：`data.handRaised` (bool)。示例：

```json
{
  "type": "SET_HAND",
  "timestamp": 1680000000,
  "data": { "handRaised": false }
}
```

3) CHAT
- 方向：双向（Client -> Server -> Broadcast）
- 行为变更：客户端发送 CHAT 后不再做本地即时回显；由服务器负责广播并回显给所有已登录客户端。Teacher UI 与 Student UI 均依赖服务器广播作为唯一消息来源以避免重复显示。
- 数据示例（broadcast）:

```json
{
  "type": "CHAT",
  "timestamp": 1680000000,
  "data": { "from": "Teacher", "message": "Hello class" }
}
```

4) DISCONNECT
- 方向：Server -> Student 或 Student -> Server
- 语义变更：服务器端可发送 `DISCONNECT` 帧并附带 `reason` 字段以便客户端显示断开原因（例如软封禁、管理员操作等）。客户端在收到该帧后会发出本地信号 `serverInitiatedDisconnect(reason)`，UI 层可据此弹窗并执行清理；客户端仍可根据 `m_userInitiatedDisconnect` 决定是否触发自动重连策略。
- 数据示例：

```json
{
  "type": "DISCONNECT",
  "timestamp": 1680000000,
  "data": { "reason": "You have been ignored by the teacher" }
}
```

5) ignore/unignore（软封禁）
- 行为：原来的 Kick 操作已改为服务端可撤销的 soft-ban（ignore/unignore）。服务端维护被忽略学生列表，忽略的学生仍可连接，但其 `CHAT`/`HAND_RAISE` 等消息被服务器静默忽略。
- 被忽略学生的行为：
  - 心跳消息仍然被回应（避免超时断开）
  - `CHAT` 消息：发送的消息被丢弃，不接收广播消息
  - `HAND_RAISE`/`HEARTBEAT` 中的举手状态变更：被忽略，不广播
- 信号变更（2026-05-12）：
  - `clientConnected(clientId)` → `clientConnected(clientId, studentId, studentName)`
  - `clientDisconnected(clientId)` → `clientDisconnected(clientId, studentId)`
  - `studentHandStateChanged(clientId, raised)` → `studentHandStateChanged(clientId, studentId, studentName, raised)`
  - `studentIgnoredChanged(clientId, ignored)` → `studentIgnoredChanged(clientId, studentId, ignored)`
  - `heartbeatTimeout(clientId)` → `heartbeatTimeout(clientId, studentId)`

兼容性注意：
- 新增字段对向后兼容：老客户端应忽略未知字段，服务器在广播时尽量保留向后兼容性。
- 若计划布署到生产环境，建议在变动发布说明中注明协议变动点并要求 QA 做回归测试。

代码位置参考：
- `Student/src/client/class_client.cpp`（DISCONNECT 处理、CHAT buffer）
- `Student/inc/client/class_client.h`（新增信号 `serverInitiatedDisconnect`）
- `Teacher/src/widget/main_window/main_window.cpp`（chat 去重、StartClass/MDI 行为）
