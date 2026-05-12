# 学生端屏幕监视功能 - 实现总结

**日期**: 2026-05-12  
**状态**: 核心功能已实现，集成层待完成

## 完成的工作

### 1. 网络协议扩展 ✅
- **新文档**: `llm-memory/screen_capture_protocol.md`
- **新消息类型**:
  - `SCREEN_CONFIG` (教师→学生): 配置截图间隔和质量
  - `SCREEN_CAPTURE` (学生→教师): 发送屏幕截图(Base64编码JPEG)

### 2. 教师端 Settings UI ✅
- **文件**: `Teacher/src/widget/settings/remote_settings_dialog.*`
- **新配置项**:
  - StudentScreenFlashTime: 30秒到5分钟，默认60秒
  - JPGQuality: 0-100，默认70%
- **持久化**: QSettings("ClassLAN", "Teacher")

### 3. Student Viewer 按钮整理 ✅
- **文件**: `Teacher/src/widget/student_viewer/student_viewer.*`
- **改进**:
  - 将Clear Hand、Kick、Unignore按钮从CPP动态创建改为.ui定义
  - 添加Screen View按钮
  - 添加Selected计数标签
  - 完善按钮enable/disable逻辑

### 4. 学生端屏幕捕获 ✅
- **文件**: `Student/src/client/class_client.*`
- **功能**:
  - 接收SCREEN_CONFIG消息，配置定时器
  - 定时使用QScreen::grabWindow()捕获全屏
  - 使用QImage压缩为JPEG格式（指定质量）
  - Base64编码并通过SCREEN_CAPTURE消息发送
  - 断开连接时停止定时器

### 5. 教师端屏幕缓存与信号 ✅
- **文件**: `Teacher/inc/server/class_server.*`
- **功能**:
  - 缓存每个客户端最新的屏幕图像
  - SCREEN_CAPTURE消息处理（忽略被屏蔽的学生）
  - 发送screenCaptureReceived信号到UI
  - setScreenConfig方法广播新配置到所有已连接客户端

### 6. 屏幕查看窗口组件 ✅
- **文件**: `Teacher/src/widget/student_viewer/student_screen_widget.*`
- **功能**:
  - 独立窗口显示学生屏幕
  - 自动缩放以适应窗口
  - 显示学生名称、ID、状态和分辨率
  - 学生离线/被屏蔽时显示相应状态
  - 窗口关闭时通知父窗口

### 7. 数据结构定义 ✅
- **Teacher/inc/main.h**: `ScreenConfig`结构体
- **Student/inc/main.h**: `ScreenConfig`结构体

## 待完成的工作（集成层）

### MainWindow 集成 ⏳
需要在 `Teacher/src/widget/main_window/main_window.*` 中：

1. **在 startClass 时初始化配置**:
   ```cpp
   int interval = settings.value("Remote/screenFlashTime", 60).toInt() * 1000;
   int quality = settings.value("Remote/jpgQuality", 70).toInt();
   m_classServer->setScreenConfig(interval, quality);
   ```

2. **连接信号**:
   ```cpp
   connect(m_studentViewerWidget, &StudentViewer::screenViewRequested, 
           this, &MainWindow::onScreenViewRequested);
   connect(m_classServer, &ClassServer::screenCaptureReceived,
           this, &MainWindow::onScreenCaptureReceived);
   connect(m_classServer, &ClassServer::clientDisconnected,
           this, &MainWindow::onClientDisconnected);
   ```

3. **实现slots**:
   - `onScreenViewRequested(clientId, studentId)`: 创建StudentScreenWidget
   - `onScreenCaptureReceived(clientId, studentId, jpegData, w, h)`: 更新显示
   - `onClientDisconnected(clientId, studentId)`: 关闭相应窗口

4. **窗口生命周期**:
   ```cpp
   // 在MainWindow中维护map: QMap<QString, QPointer<StudentScreenWidget>>
   // 确保窗口关闭时清理
   ```

## 已处理的特殊情况

### 被屏蔽(Ignored)学生 ✅
- ❌ 服务器不向被屏蔽学生发送SCREEN_CONFIG
- ❌ 被屏蔽学生的SCREEN_CAPTURE被静默丢弃
- ✅ 未屏蔽学生的截图正常处理

### 网络安全 ✅
- 所有SCREEN_CONFIG和SCREEN_CAPTURE消息通过SSL/TLS加密
- Base64编码在加密前进行（冗余但安全）

### 性能考虑 ✅
- 典型截图: 1920×1080 @ 70% JPEG ≈ 150-300 KB
- Base64开销: +33% ≈ 200-400 KB/msg
- 60秒间隔: ≈ 3-7 KB/s per student
- 缓存: 仅保存最新一张，无内存泄漏风险

## 测试检查清单

- [ ] 教师启动Server，验证StudentScreenFlashTime和JPGQuality配置生效
- [ ] 学生连接，验证SCREEN_CONFIG消息被接收
- [ ] 验证定时器启动，屏幕每N秒被捕获
- [ ] 验证截图通过SCREEN_CAPTURE消息发送
- [ ] 教师点击Screen View按钮，窗口打开
- [ ] 验证屏幕图像自动更新
- [ ] 被屏蔽学生：验证不发送截图，不在查看窗口中出现
- [ ] 学生离线：验证窗口显示"Student Offline"
- [ ] 关闭查看窗口：验证无内存泄漏

## 代码注意事项

1. **CMakeLists.txt**: 已添加`student_screen_widget.h`和`.cpp`
2. **类型定义**: ScreenImage是ClassServer的内嵌类型，通过公共方法getScreenImage()访问
3. **编码依赖**: 
   - Student端: `<QScreen>`, `<QImage>`, `<QBuffer>`
   - Teacher端: `<QPixmap>`, `<QLabel>`, `<QScrollArea>`
4. **Base64处理**: 使用Qt内置的QByteArray::toBase64()和fromBase64()

## 相关文档

- [通信状态机](llm-memory/comm_stat_machine.md)
- [屏幕捕获协议](llm-memory/screen_capture_protocol.md)
- [两步认证](llm-memory/two_step_auth.md)

---

**下一步**: 完成MainWindow集成，运行完整测试，解决任何编译或运行时问题。
