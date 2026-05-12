# Kick Policy (Teacher-side)

目的：规范教师端“Kick”操作的协议与实现行为，避免客户端被不可恢复地强制断开。

背景：历史实现中教师端的 Kick 操作调用 `ClassServer::disconnectClient()`，会向学生发送 `DISCONNECT` 并关闭 socket，导致学生无法平滑重连、影响用户体验与调试。为减少破坏性，决定取消教师端主动断开连接的默认行为。

新策略（生效）：

- 教师界面上的 `Kick` 按钮不再触发服务器端的 `DISCONNECT`（不关闭 socket、不撤销 session token）。
- 默认行为为“静默/忽略”：教师端在本地记录该学生为已被标注（例如 `ignored`），并在教师 UI 上反映（无需广播给学生）。教师端可以选择在 UI 中高亮或隐藏该学生，但不对其网络连接或会话状态做出破坏性操作。
- 可选扩展：如果未来需要可见通知，教师端可以改为发送非破坏性的通知消息（例如 `WARN` / `NOTICE`），但这不是当前默认行为。

实现说明（当前变更）：

- 在 `Teacher/src/widget/main_window/main_window.cpp` 中，`StudentViewer::kickRequested` 的处理不再调用 `ClassServer::disconnectClient()`。改为记录/日志并在 UI 层处理（例如禁用交互或标记）。
- `ClassServer::disconnectClient()` 保留用于系统性停服或管理员紧急断开，但不会由教师的 Kick 操作触发。

服务器端实现（2026-05-09 / 2026-05-12）:

- 已在 `ClassServer` 层实现“软封禁/忽略”机制：调用 `ignoreStudent(studentId)` 会把对应 `studentId` 记录在服务器的忽略集合中（`m_ignoredStudentIds`），并在其重新连接或已连接时将对应 `ClientInfo::ignored` 置为 true，同时发出 `studentIgnoredChanged(clientId, studentId, true)` 信号以更新 UI。
- 取消忽略通过 `unignoreStudent(studentId)` 实现，会从集合中移除并发出 `studentIgnoredChanged(clientId, studentId, false)`。
- 被忽略的学生：
  - 服务器仍然维持其 socket/会话（不会强制断开）
  - 会回应心跳以避免超时
  - 会静默忽略业务消息：
    - `CHAT` 消息：来自被忽略学生的消息被丢弃；被忽略学生不会收到广播的聊天消息
    - `HAND_RAISE`：状态变更不会被服务器采纳或广播
    - 举手状态变化（通过 HEARTBEAT）：不会被处理或广播
- 教师端点击 Kick 将切换服务器的忽略状态（忽略 -> 取消忽略），不再导致断开连接，UI 会显示 `[Kicked]` 标记。

该实现确保教师可以临时屏蔽学生的互动行为而不造成无法重连的强断开，且支持随后取消该屏蔽。

兼容性说明：

- 客户端无需特别处理：不会收到 `DISCONNECT`，因此不会被强制断开。
- 如果需要后续增加“软封禁/忽略在服务器端”（例如服务器不再处理来自被忽略学生的业务消息），应在 `ClassServer` 中额外实现 `ignoreStudent()` 与消息过滤机制，此为可选后续改进。

更新日志：
- 2026-05-09: 将教师 Kick 改为静默标记，移除 UI 中触发 `disconnectClient` 的调用。

请在需要进一步将该策略下沉到服务器层（真正忽略消息）时告知，我会继续补齐对应的 `ClassServer` 修改和测试覆盖。