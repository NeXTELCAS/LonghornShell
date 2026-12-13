# Longhorn Shell

> **Longhorn 素材声明**　可选的 `Longhorn-4074-v0.1.0.zip` 由爱好者整理，包含多个 Longhorn 版本的壁纸、侧边栏图片、图标和音效，部分图标从截图提取。素材权利归微软及其他原权利人所有，**再分发授权尚未核实**。项目的 Apache-2.0 许可覆盖代码和原创 Jade 包，不涵盖这份第三方合集。

[English](README.en.md) · [使用指南](docs/README.md) · [版本说明](docs/v0.1.0.md) · [恢复桌面](docs/recovery.md)

在 Windows 11 上体验 Longhorn Build 4074 的双栏开始菜单、任务栏、侧边栏和玻璃窗口。**双击 EXE 只打开控制中心，保留 Windows 桌面。** 无需安装或管理员权限。

![Longhorn Shell 的双栏开始菜单、透明设置窗口和带模拟时钟的侧边栏](docs/desktop.png)

*桌面效果图使用示例账户和演示背景。内置 Jade 使用青色星芒开始按钮，默认保留你的 Windows 壁纸。*

## [下载 v0.1.0](https://github.com/NeXTELCAS/LonghornShell/releases/tag/v0.1.0)

**正式版** · Windows 11 · 中英文控制面板 · 英文桌面 · EXE 未签名

请先保存工作并退出其他正在运行的 Longhorn Shell。首次体验建议使用测试账户或虚拟机。

1. 打开 Windows **设置 → 系统 → 系统信息**，查看“系统类型”。从 v0.1.0 的发布附件中选择一个文件。

   | 你的设备 | 免安装版文件 |
   | --- | --- |
   | Intel 或 AMD 处理器的 x64 电脑 | [`LonghornShell-v0.1.0-x64.exe`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/LonghornShell-v0.1.0-x64.exe) |
   | Windows on Arm，包括 Apple 芯片 Mac 上的 Windows 11 Arm 虚拟机 | [`LonghornShell-v0.1.0-arm64.exe`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/LonghornShell-v0.1.0-arm64.exe) |

2. 在下载目录打开 PowerShell，运行 `Get-FileHash .\LonghornShell-v0.1.0-x64.exe -Algorithm SHA256`，与 [SHA256SUMS.txt](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/SHA256SUMS.txt) 的对应值核对。Arm 设备请换成对应文件名。
3. 双击 EXE 打开 **Longhorn 控制中心**。右上角可切换简体中文和英文。先选择桌面组件、快捷键和素材包。点击 **启动 Longhorn** 才会切换桌面。关闭面板不影响已启动的桌面，随时可双击 EXE 再次打开面板。

**切回 Windows 11** 时，点控制中心的 **恢复 Windows**，或右键单击 Longhorn 任务栏，选择 **Exit Longhorn Shell**。再关闭控制中心和仍打开的 Longhorn 文件夹、设置窗口，就可以删除 EXE。任务栏没有恢复时，请看[恢复步骤与偏好设置](docs/recovery.md)。

## 管理素材包

首次启动 Longhorn 桌面时，内置的 **Jade** 会提供青色星芒开始按钮、两张侧边栏轮播图和菜单音效。程序保留当前壁纸和已有的自定义素材设置。

打开 **Longhorn 控制中心 → 素材包**。按 **导入 ZIP** 直接选 ZIP 并确认，或用 **关联文件夹** 关联本地文件夹。Longhorn 桌面正在运行时会立即刷新，否则下次启动时生效。点击 **选择壁纸** 预览并单独确认壁纸，点击 **使用 Jade** 切回内置包。

[导入教程与格式限制](docs/resources.md) · [下载 Jade 模板 ZIP](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/Jade-v0.1.0.zip)

**可选的 Longhorn 素材包** · [下载 Longhorn-4074-v0.1.0.zip](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/Longhorn-4074-v0.1.0.zip)。导入后，控制中心会显示 **自定义**，请核对 24 张壁纸、20 张轮播图、12 个图标和 5 个音效。

## 启动 Longhorn 后的快捷操作

| 操作 | 体验 |
| --- | --- |
| 按 **Win**，直接输入关键字 | 在双栏开始菜单里查找程序和设置 |
| 将鼠标悬停在侧边栏时钟上 | 展开日历。右键单击磁贴可以调整顺序或移除 |
| **Win+E** | 打开带 Jade 标题栏的 Longhorn 资源管理器 |
| **Ctrl+T**、**Ctrl+Tab**、**Ctrl+W** | 新建、切换、关闭文件夹标签。每个窗口最多六个标签，各自保留浏览历史 |
| **Win+I**，再按 **Ctrl+F** | 按熟悉的 Windows 11 分类搜索设置。部分项目会转到系统原生详情页 |

## 会改动哪些地方

启动 Longhorn 桌面后，程序与 Windows 资源管理器同时运行，临时隐藏原任务栏、响应桌面快捷键，并可为标准标题栏应用 Jade 配色。程序会保存偏好设置和本地诊断日志。你主动修改的文件和系统设置在退出后仍然生效。

在控制中心点击 **更多设置**，可以调整玻璃效果、任务栏和开始菜单。免安装版采用自绘图形，也会调用电脑现有的图标和声音。它保留系统原有的启动项、文件夹打开方式、更新策略、登录界面和系统文件。应用自己绘制的标签栏仍保留原样。管理员窗口或虚拟机宿主可能拦截快捷键。

已在 Windows 11 Pro Arm 上测试，包括 x64 转译。原生 x64 电脑、网络驱动器及多显示器仍待验证。

这是 **NeXTELCAS** 制作的独立爱好者项目，与微软没有隶属或赞助关系。Windows 和 Longhorn 名称用于说明适用平台和设计来源。

[反馈问题](docs/feedback.md) · [从源码构建](docs/build.md)

## 参与开发

请先阅读[构建与测试指南](docs/build.md)。提交修复时，请注明 Windows 版本、处理器架构、复现步骤和测试结果。改动桌面行为后，请检查退出时 Windows 任务栏能否恢复。分享截图或日志前请隐去个人信息。

## 开源许可

版权所有 © 2026 NeXTELCAS。项目代码和原创 Jade 包采用 [Apache License 2.0](LICENSE)。Windows、相关商标和系统资源的权利归各自权利人所有。
