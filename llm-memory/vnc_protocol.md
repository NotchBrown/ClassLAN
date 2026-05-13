# VNC 协议与口令规范

## 概述

本项目使用 `Lib/libvncserver` 库实现 VNC 屏幕广播功能。本文档记录 VNC 口令要求、认证机制及控制/只读模式的实现细节。

## VNC 口令要求

### 核心限制

| 属性 | 说明 |
|------|------|
| **最大长度** | 8 字节（超过部分会被截断） |
| **最小长度** | 无硬性限制，建议至少 6 位 |
| **字符类型** | 任意 ASCII 字符 |
| **加密算法** | DES（使用固定密钥存储） |

### 口令处理机制

从 `libvncserver/src/common/vncauth.c` 可以看到口令处理逻辑：

```c
// 口令被填充/截断为固定的 8 字节
for (i = 0; i < 8; i++) {
    if (i < strlen(passwd)) {
        key[i] = passwd[i];      // 取前 8 个字符
    } else {
        key[i] = 0;              // 不足 8 位用 null 填充
    }
}
```

**关键点**：
- 口令超过 8 位时，**只使用前 8 个字符**
- 口令不足 8 位时，自动用 `\0` 填充
- 口令文件存储的是 DES 加密后的密文（使用固定密钥 `{23,82,107,6,35,78,88,7}`）

### 安全建议

1. **口令长度**：建议使用 8 位强口令
2. **避免弱口令**：不要使用简单的字典词汇
3. **配合 TLS**：建议配合 TLS 加密传输以提高安全性

## 控制和只读模式

### 实现机制

libvncserver 支持通过多口令机制区分控制模式和只读模式：

```c
// src/libvncserver/main.c - rfbCheckPasswordByList
for(passwds=(char**)cl->screen->authPasswdData; *passwds; passwds++, i++) {
    rfbEncryptBytes(auth_tmp, *passwds);
    if (memcmp(auth_tmp, response, len) == 0) {
        // 当索引 >= authPasswdFirstViewOnly 时，设为只读模式
        if(i >= cl->screen->authPasswdFirstViewOnly)
            cl->viewOnly = TRUE;
        return(TRUE);
    }
}
```

### 配置参数

| 参数 | 作用 |
|------|------|
| `authPasswdData` | 口令列表（以 `NULL` 结尾的字符串数组） |
| `authPasswdFirstViewOnly` | 只读口令的起始索引 |

### 使用示例

```c
char* passwords[] = {"controlpass", "readonlypass1", "readonlypass2", NULL};
rfbScreen->authPasswdData = passwords;
rfbScreen->authPasswdFirstViewOnly = 1;  // 索引 0 是控制口令，1+ 是只读口令
rfbScreen->passwordCheck = rfbCheckPasswordByList;
```

### 模式对比

| 权限 | 屏幕查看 | 键盘输入 | 鼠标输入 |
|------|---------|---------|---------|
| **控制模式** | ✅ | ✅ | ✅ |
| **只读模式** | ✅ | ❌ | ❌ |

## 认证流程

```
客户端连接 → 发送安全类型列表 → 客户端选择认证类型 → 
发送 16 字节随机挑战 → 客户端加密响应 → 验证响应 → 
设置 viewOnly 标志（如适用）→ 建立连接
```

## 相关文件

- `Lib/libvncserver/src/common/vncauth.c` - 口令加密/解密
- `Lib/libvncserver/src/libvncserver/auth.c` - 认证协议处理
- `Lib/libvncserver/src/libvncserver/main.c` - 口令检查逻辑

## 注意事项

1. **口令存储安全**：口令文件使用固定密钥 DES 加密，安全性有限，建议仅存储于安全位置
2. **网络传输**：VNC 口令认证本身不加密传输，建议配合 TLS 使用
3. **口令管理**：定期更换口令，避免使用相同口令用于控制和只读模式

---
**最后更新**：2026-05-12
