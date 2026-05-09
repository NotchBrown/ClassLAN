

Based on the code map and my analysis of the project structure, here's a comprehensive README for this project:

---

# ClassLAN

一个面向计算机课堂的局域网屏幕广播与教学管控系统。

## 项目简介

ClassLAN 是一个用于计算机课堂教学的局域网系统，支持教师端进行屏幕广播、学生管理和课堂控制。系统采用 C++ / Qt 开发，分为教师端（Teacher）和学生端（Student）两个应用。

## 功能特性

### 教师端 (Teacher)
- **课堂管理**：创建、管理班级和学生
- **远程控制**：开启/结束课堂，远程控制学生屏幕
- **学生查看**：缩略图/列表视图查看学生屏幕
- **举手管理**：查看学生举手状态，一键取消
- **踢出学生**：将违规学生踢出课堂
- **数据库管理**：支持多班级数据库，CSV 导入导出

### 学生端 (Student)
- **连接课堂**：通过口令连接教师服务器
- **签到验证**：两步验证机制（口令+签到）
- **屏幕广播**：接收教师屏幕广播
- **举手**：课堂上可举手提问
- **聊天**：与教师进行文字沟通

## 系统架构

```
├── Student/              # 学生端应用
│   ├── inc/             # 头文件
│   │   └── widget/      # UI 组件
│   └── src/             # 源文件
│       └── widget/      # UI 实现
│
├── Teacher/             # 教师端应用
│   ├── inc/             # 头文件
│   │   ├── server/      # 服务器
│   │   ├── service/     # 业务服务
│   │   └── widget/     # UI 组件
│   └── src/             # 源文件
│       ├── server/      # 服务器实现
│       ├── service/    # 业务服务实现
│       └── widget/      # UI 实现
│
└── llm-memory/          # 设计文档
    ├── chat_protocol.md
    ├── comm_stat_machine.md
    ├── hand_protocol.md
    └── two_step_auth.md
```

## 消息协议

系统采用 JSON 格式进行网络通信，支持以下消息类型：

- `AUTH_REQUEST` / `AUTH_RESPONSE` - 口令验证
- `SIGN_IN_REQUEST` / `SIGN_IN_RESPONSE` - 签到验证
- `HEARTBEAT` - 心跳保活
- `DISCONNECT` - 断开连接

详细协议说明请参考 `llm-memory/` 目录下的设计文档。

## 构建要求

- Qt 5.15+
- CMake 3.16+
- C++17 编译器

## 构建方法

### Linux/macOS

```bash
# 构建教师端
cd Teacher
mkdir build && cd build
cmake .. && make

# 构建学生端
cd Student
mkdir build && cd build
cmake .. && make
```

### Windows

```powershell
.\script\build.ps1
```

## 使用说明

### 教师端启动

1. 启动教师端应用
2. 打开「班级管理」，添加班级和学生数据
3. 点击「开启课堂」，设置端口和口令
4. 学生连接后可查看屏幕并进行管控

### 学生端启动

1. 启动学生端应用
2. 输入教师 IP 地址和端口
3. 输入口令进行验证
4. 验证通过后进行签到
5. 即可接收教师屏幕广播

## 许可证

本项目仅供学习交流使用，请勿用于商业目的。

---

This README provides a clear overview of the ClassLAN classroom management system, its architecture, build instructions, and usage. Since the project appears to be primarily in Chinese (based on the namespace `student`/`teacher` and Chinese UI labels), I've documented it in Chinese as default.