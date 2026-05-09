# Cutover 指南 — 将近期修改割接到 llm-memory

日期：2026-05-09
作者：自动化助手

目的：把近期在 Teacher/Student 端完成的改动整理归档到 `llm-memory`，包含变更清单、部署/验证步骤与回退建议，便于人工审查与发布。

变更概览：
- Teacher 端：
  - `openClassSettings()`：在 MDI 子窗中 Accept/Reject 时会关闭子窗并持久化 defaults（见 Teacher/src/widget/main_window/main_window.cpp）
  - `StartClassDialog`：改为 MDI 子窗，在 `accepted()` 时进行参数校验并启动服务器；启动后会打开 Student Viewer 并应用 runtime 设置（见 Teacher/src/widget/main_window/main_window.cpp）
  - Chat 去重：`MainWindow::onChatMessageReceived` 在 chat widget 存在时不再重复 append，只在 widget 不存在时 buffer（避免双写）

- Student 端：
  - `ClassClient`：在接收到服务器端 `DISCONNECT` 帧时会解析 `reason` 并 emit `serverInitiatedDisconnect(reason)`；客户端仍沿用自动重连/backoff 策略（见 Student/src/client/class_client.cpp / Student/inc/client/class_client.h）
  - Student UI（MainWindow）订阅 `serverInitiatedDisconnect`，以弹窗提示原因并清理连接 UI 状态（见 Student/src/widget/main_window/main_window.cpp）

- 日志：Teacher/Student 在 `main.cpp` 中安装 Qt 消息处理器，日志写入 `%APPDATA%/ClassLANDebug/Teacher.log` 与 `.../Student.log`（见 Teacher/inc/main.h 与 Student/inc/main.h）

- 文档：已在 `llm-memory` 中新增 `ui_behavior.md`、`cutover.md`、`protocol_changes.md`（后两者为本次新增）。

受影响的主要文件（便于审计）：
- [Teacher/src/widget/main_window/main_window.cpp](Teacher/src/widget/main_window/main_window.cpp)
- [Teacher/inc/widget/main_window/main_window.h](Teacher/inc/widget/main_window/main_window.h)
- [Teacher/src/widget/chat/teacher_chat_widget.cpp](Teacher/src/widget/chat/teacher_chat_widget.cpp)
- [Student/src/client/class_client.cpp](Student/src/client/class_client.cpp)
- [Student/inc/client/class_client.h](Student/inc/client/class_client.h)
- [Student/src/widget/main_window/main_window.cpp](Student/src/widget/main_window/main_window.cpp)
- [llm-memory/ui_behavior.md](llm-memory/ui_behavior.md)

部署（建议流程）：
1. 合并本变更分支到测试分支（或直接在 CI 中构建）。
2. 本地/CI 构建：

```powershell
cd D:\ClassLAN
.\script\build.ps1 -QtBin D:\QT\6.11.0\mingw_64\bin -Jobs 8
```

3. 启动 Teacher 应用，打开 `Class Settings`（验证 OK/Cancel 会关闭 MDI 子窗）；打开 `Start Class`（MDI）并启动课程。
4. 启动 Student 应用，连接并签入；验证 Chat、hand raise 与 disconnect 行为。

验证项（逐条）：
- Class Settings：在 MDI 中修改后点 OK -> 子窗关闭，QSettings 写入 `ClassDefaults/*`。
- Start Class：以 MDI 打开并 `accepted()` 后能成功启动服务器（StudentViewer 自动打开，runtime 设置生效）。
- Chat：Teacher 与 Student 互发消息，Teacher 不会出现重复消息（仅由服务器广播并在 chat widget 中显示一次）。
- Server-initiated DISCONNECT：教师端若发起断开或软封禁（ignore）导致客户端断开，Student 应弹窗显示服务器给出的 `reason`，同时客户端启动的重连策略继续按设定运行。
- 日志：检查 `%APPDATA%/ClassLANDebug/Teacher.log` 与 `.../Student.log` 有相应记录。

回退建议：
1. 若需要快速回退，使用 git 回退到变更前提交：

```bash
git revert <commit-id>
或
git checkout -- <path/to/file>
```

2. 若部署在 CI，请使用 CI 的回滚/重新部署功能并重新运行验证步骤。

备注：本次改动部分涉及协议行为（`DISCONNECT` 的 `reason` 字段，以及 chat 回放/缓存行为）。请在发布时通知 QA 进行端到端兼容性验证，确认旧客户端能兼容未知/新增字段。
