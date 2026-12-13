# Longhorn Shell

[English](README.en.md) · [使用指南](docs/README.md) · [版本说明](docs/v0.1.0.md) · [恢复桌面](docs/recovery.md)

给 Windows 11 换上 Windows Longhorn Build 4074 的复古界面。下载一个 EXE，双击就能用上双栏开始菜单、深色任务栏、侧边栏和 Jade 玻璃窗口。**无需安装，无需管理员权限。**

![Longhorn Shell 的双栏开始菜单、透明设置窗口和带模拟时钟的侧边栏](docs/desktop.png)

*图片由早期预览版的界面渲染器生成，使用示例账户和演示背景。新版默认使用 Jade 星芒按钮，保留你自己的桌面壁纸。*

## [下载 v0.1.0](https://github.com/NeXTELCAS/LonghornShell/releases/tag/v0.1.0)

**公开预览版** · Windows 11 · 英文界面 · EXE 尚未签名

先保存工作，本次 v0.1.0 已重新发布，旧文件的校验值已变更。请以当前发布页为准。首次体验建议使用测试账户或虚拟机。如果之前安装过 Longhorn Shell，请先退出正在运行的旧版。

1. 打开 Windows **设置 → 系统 → 系统信息**，查看“系统类型”。从 v0.1.0 的发布附件中选择一个文件。

   | 你的设备 | 免安装版文件 |
   | --- | --- |
   | Intel 或 AMD 处理器的 x64 电脑 | [`LonghornShell-v0.1.0-x64.exe`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/LonghornShell-v0.1.0-x64.exe) |
   | Windows on Arm，包括 Apple 芯片 Mac 上的 Windows 11 Arm 虚拟机 | [`LonghornShell-v0.1.0-arm64.exe`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/LonghornShell-v0.1.0-arm64.exe) |

2. 在下载目录打开 PowerShell，运行 `Get-FileHash .\LonghornShell-v0.1.0-x64.exe -Algorithm SHA256`，与 [SHA256SUMS.txt](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/SHA256SUMS.txt) 的对应值核对。Arm 设备请换成对应文件名。
3. 双击 EXE。看到 Longhorn 任务栏后，打开 **Start → Longhorn Control**，可以调整透明度、快捷键和桌面组件。

**切回 Windows 11** 时，右键单击 Longhorn 任务栏，选择 **Exit Longhorn Shell**。再单独关闭仍打开的 Longhorn 文件夹和设置窗口，就可以删除 EXE。任务栏没有恢复时，请看[恢复步骤与偏好设置](docs/recovery.md)。

## 管理素材包

默认启用内置的 **Jade**。无需额外下载，首次启动会加载青色星芒开始按钮、两张侧边栏轮播图和菜单音效。程序保留当前壁纸和已有的自定义素材设置。

打开 **Start → Longhorn Control → Resource packs**。按 **Import ZIP...** 直接选 ZIP 并确认，或用 **Link folder...** 关联本地文件夹。图标、轮播图和音效立即更新。点击 **Choose wallpaper...** 预览并单独确认壁纸，点击 **Use Jade** 切回内置包。

[导入教程与格式限制](docs/resources.md) · [下载 Jade 模板 ZIP](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/Jade-v0.1.0.zip)

### 为什么没有附带 Longhorn 原版素材？

我们尚未确认有权再分发原版壁纸、界面图片、图标和音效。[微软的使用指南](https://www.microsoft.com/en-us/legal/intellectualproperty/copyright/permissions)对预发布版截图和产品图标的使用也有限制。即使能在 Wiki 上下载某张图片，也不能据此判断它可以随软件分发。项目的 Apache-2.0 许可覆盖我们自己的代码和原创 Jade 示例包。你可以在本机导入自己有权使用的素材，无需上传。

## 从这里开始

| 操作 | 体验 |
| --- | --- |
| 按 **Win**，直接输入关键字 | 在双栏开始菜单里查找程序和设置 |
| 将鼠标悬停在侧边栏时钟上 | 展开日历。右键单击磁贴可以调整顺序或移除 |
| **Win+E** | 打开带 Jade 标题栏的 Longhorn 资源管理器 |
| **Ctrl+T**、**Ctrl+Tab**、**Ctrl+W** | 新建、切换、关闭文件夹标签。每个窗口最多六个标签，各自保留浏览历史 |
| **Win+I**，再按 **Ctrl+F** | 按熟悉的 Windows 11 分类搜索设置。部分项目会转到系统原生详情页 |

## 会改动哪些地方

程序与 Windows 资源管理器同时运行，临时隐藏原任务栏、响应桌面快捷键，并可为标准标题栏应用 Jade 配色。程序会保存偏好设置和本地诊断日志。你主动修改的文件和系统设置在退出后仍然生效。

免安装版采用自绘图形，调用电脑现有的图标和声音，控制选项集成在设置中。它保留系统原有的启动项、文件夹打开方式、更新策略、登录界面和系统文件。应用自己绘制的标签栏仍保留原样。管理员窗口或虚拟机宿主可能拦截快捷键。

已在 Windows 11 Pro Arm 上测试，包括 x64 转译。原生 x64 电脑、网络驱动器及多显示器仍待验证。

这是 **NeXTELCAS** 制作的独立爱好者项目，与微软没有隶属或赞助关系。Windows 和 Longhorn 名称用于说明适用平台和设计来源。

[反馈问题](docs/feedback.md) · [从源码构建](docs/build.md)

## 参与开发

请先阅读[构建与测试指南](docs/build.md)。提交修复时，请注明 Windows 版本、处理器架构、复现步骤和测试结果。改动桌面行为后，请检查退出时 Windows 任务栏能否恢复。分享截图或日志前请隐去个人信息。

## 开源许可

版权所有 © 2026 NeXTELCAS。Longhorn Shell 使用 [Apache License 2.0](LICENSE) 开源。Windows、相关商标和系统资源的权利归微软所有。本项目不包含 Windows 操作系统或原版 Longhorn 素材包。
