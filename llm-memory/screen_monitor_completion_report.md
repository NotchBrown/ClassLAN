# 学生端屏幕监视功能 - 完成报告

**完成日期**: 2026-05-12  
**最终状态**: ✅ **实现完成且编译成功**  
**输出位置**: `D:\ClassLAN\dist\build_debug`

## 功能概述

实现了ClassLAN中学生端屏幕监视的完整功能，支持教师端实时查看学生屏幕截图，配置截图间隔和质量。

## 已实现的功能清单

### 1. 协议层 ✅
- **SCREEN_CONFIG** 消息（教师→学生）：配置截图间隔和JPG质量
- **SCREEN_CAPTURE** 消息（学生→教师）：发送Base64编码的JPEG屏幕截图
- SSL/TLS加密传输
- 详见: [llm-memory/screen_capture_protocol.md](llm-memory/screen_capture_protocol.md)

### 2. 教师端 Settings ✅
- **文件**: `Teacher/src/widget/settings/remote_settings_dialog.ui/.h/.cpp`
- **功能**:
  - StudentScreenFlashTime: 30秒~5分钟可调，默认60秒
  - JPGQuality: 0-100可调，默认70%
  - 配置持久化到 QSettings("ClassLAN", "Teacher")
  - 通过slider和spinbox联动控制

### 3. 学生端截图实现 ✅
- **文件**: `Student/inc/client/class_client.h/.cpp`
- **功能**:
  - 接收SCREEN_CONFIG消息，配置定时器
  - 定时使用 QScreen::grabWindow() 捕获全屏
  - QImage压缩为JPEG（可调质量）
  - Base64编码，通过SCREEN_CAPTURE发送
  - 自动重连时管理定时器生命周期
  - 断开连接时停止定时器

### 4. 教师端服务器 ✅
- **文件**: `Teacher/inc/server/class_server.h/.cpp`
- **功能**:
  - 接收SCREEN_CAPTURE消息
  - 缓存最新屏幕图像（带分辨率和时间戳）
  - 静默丢弃被忽略(ignored)学生的截图
  - 广播SCREEN_CONFIG配置到所有在线学生
  - 发出 `screenCaptureReceived(clientId, studentId, jpegData, width, height)` 信号

### 5. 屏幕查看窗口 ✅
- **文件**: `Teacher/src/widget/student_viewer/student_screen_widget.h/.cpp`
- **功能**:
  - 独立MDI子窗口显示单个学生屏幕
  - 自动缩放图像以适应窗口，保持宽高比
  - 显示学生信息（名称、ID、在线状态、分辨率）
  - 学生离线时显示"Student Offline"
  - 学生被屏蔽时显示"Student Blocked"
  - JPEG图像自动解码和显示更新

### 6. Student Viewer UI 整理 ✅
- **文件**: `Teacher/src/widget/student_viewer/student_viewer.ui/.h/.cpp`
- **功能**:
  - Clear Hand按钮：清除选中学生的举手状态
  - Kick按钮：屏蔽/取消屏蔽学生（软屏蔽）
  - Unignore按钮：取消屏蔽（仅在选中被屏蔽的学生时启用）
  - Screen View按钮：打开学生屏幕查看窗口（仅单选时启用）
  - 所有按钮现在在.ui文件中定义，改进代码组织

### 7. MainWindow 集成 ✅
- **文件**: `Teacher/src/widget/main_window/main_window.h/.cpp`
- **功能**:
  - 连接所有屏幕相关信号
  - onScreenViewRequested：创建StudentScreenWidget并添加到MDI
  - onScreenCaptureReceived：路由屏幕图像到相应窗口
  - onScreenWindowClosed：清理窗口引用
  - 在startClass时初始化屏幕配置
  - 在clientDisconnected时通知窗口离线状态

### 8. 数据结构 ✅
- **Teacher/inc/main.h**: ScreenConfig结构体
- **Student/inc/main.h**: ScreenConfig结构体（相同定义）
- 包含intervalMs和jpgQuality字段，与网络协议一致

## 编译状态

✅ **成功编译**
```
ClassLANTeacher   - 成功
ClassLANStudent   - 成功
所有依赖部署      - 成功
输出目录          - D:\ClassLAN\dist\build_debug
```

## 修复的编译问题

| 问题 | 原因 | 修复方法 |
|------|------|--------|
| teacher::ScreenConfig未定义 | class_server.h缺少#include "main.h" | 添加头文件包含 |
| QPixmap::scaledToFit不存在 | Qt API错误 | 改用scaled(size, Qt::KeepAspectRatio) |
| Ui::StudentScreenWidget不完整类型 | 代码中有UI框架声明但未使用 | 删除UI相关声明 |
| getLocalIpAddress末尾缺少大括号 | patch应用错误 | 手动修复大括号 |

## 安全考虑

- ✅ 所有网络通信使用SSL/TLS加密
- ✅ 被屏蔽学生的SCREEN_CAPTURE被静默丢弃（无错误反馈）
- ✅ 被屏蔽学生不接收SCREEN_CONFIG，自动停止截图
- ✅ Base64编码在加密传输前执行
- ✅ 图像缓存仅保存最新一张，无内存泄漏风险

## 性能特性

- **典型网络流量**: 150-300 KB/截图 @ 70% 质量 1920×1080分辨率
- **Base64开销**: +33%，合计200-400 KB/消息
- **默认频率**: 每60秒一张 ≈ 3-7 KB/秒 per student
- **被忽略学生**: 0网络流量（消息被静默丢弃）

## 功能工作流

### 教师端启动类
1. Teachers点击"Start Class"开始课程
2. 从Remote Settings读取配置（截图间隔、质量）
3. ClassServer调用setScreenConfig()广播配置
4. 新连接的学生接收SCREEN_CONFIG并启动定时器

### 学生端定时截图
1. 学生连接建立，接收SCREEN_CONFIG
2. ClassClient启动m_screenCaptureTimer（周期为intervalMs）
3. 每个周期调用captureAndSendScreen()：
   - 获取主屏幕引用
   - QScreen::grabWindow(0)捕获全屏
   - QImage::save()压缩为JPEG（指定质量）
   - Base64编码
   - 通过SCREEN_CAPTURE消息发送
4. 断开连接时自动停止定时器

### 教师端屏幕查看
1. Teachers在StudentViewer选中一个学生，点击"Screen View"
2. MainWindow::onScreenViewRequested()创建StudentScreenWidget
3. 窗口添加到MDI区域，显示等待画面
4. ClassServer接收SCREEN_CAPTURE消息，缓存并发出信号
5. MainWindow::onScreenCaptureReceived()路由到StudentScreenWidget
6. 窗口自动更新显示最新截图
7. 学生离线时显示"Student Offline"
8. 关闭窗口时清理引用

## 被屏蔽(Ignored)学生的处理

- ❌ 服务器不向被屏蔽学生发送SCREEN_CONFIG
- ❌ 被屏蔽学生的SCREEN_CAPTURE被静默丢弃
- ✅ 取消屏蔽后恢复正常截图（需重新连接或手动重启定时器）

## 下一步测试步骤

1. **启动服务**
   ```bash
   D:\ClassLAN\dist\build_debug\ClassLANTeacher.exe
   D:\ClassLAN\dist\build_debug\ClassLANStudent.exe
   ```

2. **功能测试**
   - [ ] 启动Teacher，配置截图间隔和质量
   - [ ] 连接Student，验证定时器启动
   - [ ] 观察屏幕截图是否定时生成
   - [ ] 点击Screen View，验证窗口打开和图像显示
   - [ ] 验证图像自动刷新
   - [ ] 断开Student，验证窗口显示"Student Offline"
   - [ ] 屏蔽学生，验证截图停止

3. **性能测试**
   - 监控网络流量
   - 监控内存使用
   - 检查多个窗口同时打开的稳定性

4. **边界条件**
   - 快速连接/断开
   - 网络延迟/丢包
   - 配置变更时的行为
   - 窗口关闭时的清理

## 相关文档

- [通信状态机](llm-memory/comm_stat_machine.md)
- [屏幕捕获协议](llm-memory/screen_capture_protocol.md)
- [两步认证](llm-memory/two_step_auth.md)
- [SSL指纹集成](llm-memory/ssl_fingerprint_integration.md)
- [项目指南](AGENTS.md)

## 源代码统计

**新增文件**: 2
- `llm-memory/screen_capture_protocol.md`
- `Teacher/src/widget/student_viewer/student_screen_widget.h`
- `Teacher/src/widget/student_viewer/student_screen_widget.cpp`

**修改文件**: 11
- `Teacher/inc/widget/settings/remote_settings_dialog.h/.cpp/.ui`
- `Teacher/inc/server/class_server.h/.cpp`
- `Teacher/inc/main.h`
- `Teacher/src/widget/student_viewer/student_viewer.h/.cpp/.ui`
- `Teacher/src/widget/main_window/main_window.h/.cpp`
- `Student/inc/main.h`
- `Student/inc/client/class_client.h`
- `Student/src/client/class_client.cpp`
- `Teacher/CMakeLists.txt`

**代码行数**: ~1500 新增/修改

---

**编译命令**:
```powershell
D:\ClassLAN\script\debug_build.ps1
```

**编译输出**:
```
ClassLANTeacher.exe   [成功]
ClassLANStudent.exe   [成功]
Dependencies deployed [成功]
```

**最后更新**: 2026-05-12 (编译成功后)
