# SSL Fingerprint Integration

目的
- 在现有证书导出/导入流程中自动加入证书指纹（SHA-256），以便客户端可以基于指纹进行后续验证（TOFU/pinning）。改动为无感：用户导出/生成/导入证书包时自动包含或保存指纹，不额外提示。

主要改动点
- Teacher & Student
  - 生成证书时：在证书文件生成完成后计算证书的 SHA-256 指纹，并写入到 `QSettings` 中：`Certificate/fingerprint_<certName>`。
  - 导出证书包（Zip）时：在 Zip 中加入 `manifest.json`，格式为 JSON，例如：
    {
      "cert": "cert_20260511_160712.crt",
      "fingerprint_sha256": "ab12..."    
    }
    manifest 会在打包时自动生成并加入 Zip（使用 PowerShell 的 `Compress-Archive`）。
  - 导入证书包时：解压 Zip 后，优先读取 `manifest.json` 中的 `fingerprint_sha256` 字段；若不存在 manifest，则计算 `.crt` 的 SHA-256 指纹。将该指纹保存到 `QSettings`：`Certificate/fingerprint_<certName>`。导入流程对用户为无感改动（仍保留现有成功/失败提示）。

文件位置（实现）
- Teacher
  - `Teacher/src/widget/settings/certificate_manager.cpp`：导出/导入/生成逻辑已修改，新增对 `manifest.json` 的写入/读取和指纹计算（使用 `QSslCertificate` + `QCryptographicHash::Sha256`）。
- Student
  - `Student/src/widget/settings/certificate_manager.cpp`：同步改动（导出/导入/生成时包含/保存指纹）。

运行时数据（设置键）
- `Certificate/default`：证书默认名（已有）。
- `Certificate/fingerprint_<name>`：保存对应证书的 SHA-256 指纹（hex，小写）。

Manifest 格式
- JSON（compact），字段：
  - `cert`：证书文件名（例如 `cert_20260511_160712.crt`）
  - `fingerprint_sha256`：证书 SHA-256 指纹（hex string）

限制与安全注意
- 指纹随证书一起被打包并分发，如果打包/传输通道不安全，攻击者可能同时替换证书和 manifest，从而伪造指纹。指纹方案适合受控/内网环境或管理员手工分发的场景。若需要更高保证，应使用内部 CA 或对 manifest 做签名。
- 当前改动仅把指纹写入 `QSettings`，尚未在客户端实现基于指纹的连接拦截逻辑（`ClassClient` 的指纹验证可作为后续任务实现）。

后续建议
- 实现 `verifyMode` 配置（`hostname|fingerprint|none`），并在 `ClassClient` 的 `encrypted` 事件中实现基于 `Certificate/fingerprint_<name>` 的验证（不匹配则拒绝连接）。
- 在 `CertificateManager` UI 显示指纹并提供复制/导出按钮，以便管理员手工核验。
- 若需跨网络安全分发，考虑对 manifest 或证书进行签名，或引入内部 CA。