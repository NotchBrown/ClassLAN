# ClassLAN 安装程序构建指南

## 概述

本文档描述了 ClassLAN 安装程序的构建流程和配置说明。使用 **Qt Installer Framework 4.11** 构建安装程序。

## 目录结构

```
install/
├── .gitignore                  # Git 忽略配置
├── config/                     # IFW 配置文件
│   ├── teacher_config.xml      # 教师端主配置
│   └── student_config.xml      # 学生端主配置
├── license/                    # 许可证文件
│   ├── ClassLAN.txt            # 项目许可证
│   ├── GPL.txt                 # GNU GPLv3
│   ├── Qt.txt                  # Qt 许可证
│   ├── VNC.txt                 # LibVNCServer 许可证
│   └── SSL.txt                 # OpenSSL 许可证
├── packages_teacher/           # 教师端组件包
│   └── com.classlan.teacher/
│       ├── data/               # 教师端程序文件（自动生成）
│       └── meta/
│           ├── package.xml     # 组件配置
│           └── installscript.qs # 安装脚本
├── packages_student/           # 学生端组件包
│   └── com.classlan.student/
│       ├── data/               # 学生端程序文件（自动生成）
│       └── meta/
│           ├── package.xml
│           └── installscript.qs
├── pack_script/                # 打包脚本
│   ├── pack_teacher.ps1        # 教师端打包
│   ├── pack_student.ps1        # 学生端打包
│   └── pack_all.ps1            # 完整打包
├── output/                     # 安装程序输出目录（自动生成）
└── llm-memory/                 # 构建文档
    └── installer_guide.md      # 本文件
```

## 依赖要求

| 依赖 | 版本 | 说明 |
|------|------|------|
| Qt | 6.11.x | GUI 框架 |
| Qt Installer Framework | 4.11 | 安装程序构建工具 |
| CMake | 3.21+ | 构建系统 |
| MinGW-w64 | 64-bit | C++ 编译器 |

## 配置文件说明

### 1. config/teacher_config.xml 和 student_config.xml

主配置文件，定义安装程序的基本属性：

```xml
<Installer>
    <Name>ClassLAN Teacher</Name>        <!-- 应用名称 -->
    <Version>0.0.2</Version>            <!-- 版本号 -->
    <Title>ClassLAN Teacher</Title>     <!-- 安装程序标题 -->
    <Publisher>ClassLAN Team</Publisher> <!-- 发布者 -->
    <StartMenuDir>ClassLAN</StartMenuDir> <!-- 开始菜单目录 -->
    <TargetDir>@ApplicationsDir@/ClassLAN/Teacher</TargetDir> <!-- 默认安装目录 -->
    <WizardStyle>Aero</WizardStyle>      <!-- 向导样式 -->
    <RunProgram>@TargetDir@/ClassLANTeacher.exe</RunProgram> <!-- 安装后运行 -->
    <MaintenanceToolName>Uninstall ClassLAN Teacher</MaintenanceToolName>
    <RemoveTargetDir>true</RemoveTargetDir> <!-- 卸载时删除目录 -->
</Installer>
```

### 2. packages_xxx/com.classlan.xxx/meta/package.xml

组件配置文件：

```xml
<Package>
    <DisplayName>ClassLAN Teacher</DisplayName>
    <Version>0.0.2</Version>
    <Licenses>
        <License name="ClassLAN License" file="ClassLAN.txt" />
        <License name="GNU GPLv3" file="GPL.txt" />
        <License name="Qt License" file="Qt.txt" />
        <License name="VNC License" file="VNC.txt" />
        <License name="SSL License" file="SSL.txt" />
    </Licenses>
    <Script>installscript.qs</Script>
</Package>
```

### 3. packages_xxx/com.classlan.xxx/meta/installscript.qs

JavaScript 安装脚本：

- `createOperations()`: 创建快捷方式
- `aboutToUninstall()`: 清理注册表

## 打包流程

### 使用打包脚本

```powershell
# 打包教师端
.\install\pack_script\pack_teacher.ps1

# 打包学生端
.\install\pack_script\pack_student.ps1

# 打包全部（教师端 + 学生端）
.\install\pack_script\pack_all.ps1

# 跳过构建步骤
.\install\pack_script\pack_all.ps1 -SkipBuild

# 跳过确认（Force 模式）
.\install\pack_script\pack_all.ps1 -Force

# 组合使用
.\install\pack_script\pack_all.ps1 -SkipBuild -Force
```

### 脚本参数说明

| 参数 | 说明 |
|------|------|
| -SkipBuild | 跳过构建步骤，直接使用已构建的文件 |
| -Force | 跳过用户确认，自动继续执行 |

### 打包脚本自动处理

1. **构建项目**（可选）
2. **清理旧文件**
3. **拷贝程序文件**到 data 目录
4. **拷贝许可证文件**到 meta 目录
5. **构建安装程序**
6. **输出到 output 目录**

## 许可证文件

许可证文件存放于 `install/license/` 目录：

- `ClassLAN.txt` - 项目自定义许可证
- `GPL.txt` - GNU General Public License v3
- `Qt.txt` - Qt 开源许可证
- `VNC.txt` - LibVNCServer 许可证
- `SSL.txt` - OpenSSL 许可证

打包脚本会自动将这些文件拷贝到各组件的 meta 目录。

## 安装程序功能

### 快捷方式创建

- 桌面快捷方式：`ClassLAN Teacher.lnk` / `ClassLAN Student.lnk`
- 开始菜单快捷方式：`ClassLAN > ClassLAN Teacher.lnk` / `ClassLAN > ClassLAN Student.lnk`

### 卸载清理

- 删除安装目录
- 删除桌面快捷方式
- 删除开始菜单快捷方式
- 清理注册表：`HKEY_CURRENT_USER\Software\ClassLAN`

## 自动更新配置

```xml
<RemoteRepositories>
    <Repository>
        <Url>https://gitee.com/your-username/classlan/repo</Url>
        <Enabled>true</Enabled>
        <DisplayName>ClassLAN Updates</DisplayName>
    </Repository>
</RemoteRepositories>
```

## Gitee 发布流程

1. 构建安装程序
2. 创建 Release 并上传安装包
3. 配置 Gitee Pages 托管更新仓库

## 版本号管理

当前版本：**V0.0.2**

使用语义化版本控制：`主版本.次版本.修订版本`

## 测试清单

- ✅ 安装程序正常运行
- ✅ 快捷方式创建正常
- ✅ 卸载程序正常工作
- ✅ 注册表清理正常
- ✅ 许可证显示正常
- ✅ 应用程序图标正确显示

---
**最后更新**：2026-05-13
