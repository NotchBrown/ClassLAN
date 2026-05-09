# Class Settings Policy

目的：记录 Class Settings（课堂默认设置）的行为约定，供开发与审查参考。

关键点：

- 默认设置与运行时设置分离：
  - `ClassSettingsDialog` 编辑并持久化为“默认设置”（persistent defaults），保存在应用配置 `QSettings("ClassLAN","Teacher")` 下的键 `ClassDefaults/allowStudentHand`、`ClassDefaults/showHandTip`、`ClassDefaults/allowPublicChat`。
  - 编辑/保存默认设置时，仅更新默认值，不应直接改变当前正在运行课堂的行为（避免中途改变课堂体验）。

- 开始课堂时复制默认值：
  - 在 `MainWindow::onStartClassTriggered()` 内，从 `QSettings` 读取上述默认值并赋值给运行时变量 `m_allowStudentHand`、`m_showHandTip`、`m_allowPublicChat`，随后启动服务器并将 `m_allowPublicChat` 应用到 `ClassServer`（`ClassServer::setAllowPublicChat()`），并将运行时设置同步到 `StudentViewer` UI。

- ClassSettings 表现为可编辑的 Default Editor（MDI 子窗）：
  - `ClassSettingsDialog` 现在在教师主界面以 MDI 子窗显示（非阻塞 modal）。当用户点击 OK 时，触发 `accepted()`，主界面接收并将新值写入 `QSettings`，更新默认值变量，但**不直接改动当前运行课堂**。

- 代码要点（位置引用）：
  - 读取/写入默认值： `Teacher/src/widget/main_window/main_window.cpp`
    - `onStartClassTriggered()`：复制默认到运行时并在启动后应用。
    - `openClassSettings()`：以 MDI 形式打开 `ClassSettingsDialog`，在 `accepted()` 回调中持久化默认值并更新内存中的默认变量。
  - 运行时变量：`m_allowStudentHand`, `m_showHandTip`, `m_allowPublicChat`（在 `MainWindow` 中）

- 运营提示/边界条件：
  - 如果需要热应用默认设置到正在运行课堂，应通过专门的“Apply to current class”按钮并提示教师确认，而不是自动保存时生效。
  - 在多实例/分布式部署中，默认设置持久化为本地应用级别；若需要由中心管理，需扩展到远程同步机制。

该文档作为仓库内的设计记录，便于今后对课堂行为策略的审计与修改。