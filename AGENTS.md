# AGENTS.md — AI 代码助手指南

目的：帮助自动化/AI 代码助手快速理解此仓库的结构、构建方式、重要位置与修改约束，避免对协议或状态机做出未经审查的变更。

快速概览
- 语言/框架：C++ (Qt 6)、CMake 构建系统。
- 主要组件：`Student/`（客户端）、`Teacher/`（服务/管理端）、`llm-memory/`（协议与设计文档）、`script/`（构建脚本）。

构建与运行（快速上手）
- 推荐工具链：Qt 6.11.x（mingw_64）、MinGW-w64（64-bit）、CMake、Windows PowerShell。
- 自动构建脚本：`script/build.ps1`（优先使用；会处理 Qt/MinGW 路径、CMake 配置与打包）。
- 手动 CMake 示例：

  powershell
  cd <repo-root>
  mkdir build && cd build
  cmake -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release ..
  cmake --build . --config Release

重要文件与链接（AI 助手应首先查看）
- 构建脚本：[script/build.ps1](script/build.ps1)
- 协议/状态机与认证文档：[llm-memory/comm_stat_machine.md](llm-memory/comm_stat_machine.md), [llm-memory/two_step_auth.md](llm-memory/two_step_auth.md)
- 学生端入口：[Student/src/main.cpp](Student/src/main.cpp)
- 教师端入口：[Teacher/src/main.cpp](Teacher/src/main.cpp)
- 学生端通讯实现：[Student/src/client/](Student/src/client/)
- 教师端服务与业务层：[Teacher/src/server/](Teacher/src/server/), [Teacher/src/service/](Teacher/src/service/)

AI 行为准则（必读，务必遵守）
- 链接而非复制：若仓库已有设计文档或规范，请在建议中引用相关文档而非复制其内容。
- 协议变更需审查：任何涉及通信协议、状态机或认证逻辑的修改，先在 `llm-memory/` 中查阅对应文档并获取人工审查批准。
- 构建/部署操作：优先调用 `script/build.ps1`；若需修改构建流程，先在 `AGENTS.md` 中记录变更理由并提交 PR。

建议的后续自定义（可由仓库维护者确认并创建）
- `skill: build-and-package`：封装常用构建/打包命令，便于自动化 CI。
- `instruction: protocol-change`：变更协议的审批流程说明（检查点与审查人列表）。

维护者联系人（请在 PR 中 @ 提交者的团队负责人）

——
该文件为最小化说明，旨在让 AI 助手迅速上手并遵守变更约束。如需把某个子系统（例如 Teacher 的学生管理）拆成单独的 agent 指令或 skill，请在此处提出 PR。

仓库自定义文件状态
- **现状**: 仓库根目录包含 `AGENTS.md`；未检测到 `.github/copilot-instructions.md` 或任何 `SKILL.md` 文件（仅在 `Lib/libvncserver/.github` 中发现维护性 workflow 文件）。
- **建议**: 若需项目级全局指令，可在 `.github/copilot-instructions.md` 中添加；若需封装常用工作流，可创建 `.github/skills/build-and-package/SKILL.md` 或 `.github/skills/protocol-change/SKILL.md`。
- **注意**: 遵循“链接而非复制”原则 — 在自定义文件中请引用 `llm-memory/` 下的协议与设计文档，而不是复制其内容。
- **联系方式**: 在创建或修改这些文件前，请在 PR 中 @ 维护者以便审查。
