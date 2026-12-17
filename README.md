# Longhorn Shell

> **Longhorn 素材声明 · 仅供学习与研究使用。**　可选的 `Theme-Longhorn-4074-v0.1.3.zip` 由爱好者整理，包含多个 Longhorn 版本的壁纸、侧边栏图片、图标和音效，部分图标从截图提取。素材权利归微软及其他原权利人所有，**再分发授权尚未核实**。项目的 Apache-2.0 许可覆盖代码和原创 Jade 包，不涵盖这份第三方合集。程序使用的 Aero 旗帜图标、四色开始标志及预览图中的第三方内容也不在代码许可范围内。

[![Download Windows x64](https://img.shields.io/badge/Download-Windows%20x64-518AF7?style=for-the-badge&logo=github&logoColor=white&labelColor=202432)](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.9/LonghornShell-v0.1.9-x64.exe)  [![Download Windows arm64](https://img.shields.io/badge/Download-Windows%20arm64-518AF7?style=for-the-badge&logo=github&logoColor=white&labelColor=202432)](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.9/LonghornShell-v0.1.9-arm64.exe)

[English](README.en.md) · [使用指南](docs/README.md) · [主题仓库](https://github.com/NeXTELCAS/LonghornShell-Themes) · [版本说明](https://github.com/NeXTELCAS/LonghornShell/releases/tag/v0.1.9) · [恢复桌面](docs/recovery.md)

在 Windows 10 和 Windows 11 上体验 Longhorn Build 4074 的双栏开始菜单、任务栏、侧边栏和玻璃窗口。**双击 EXE都只打开控制中心，点击“启动 Longhorn”才会切换桌面。** 无需安装或管理员权限。

### Longhorn 4074 · 可选原版素材包

![Longhorn 叶片壁纸、原版图标和英文设置](docs/longhorn.png)

### 内置 Jade

![Jade 桌面、中文设置和双栏开始菜单](docs/jade.png)

*两张图都由 v0.1.2 使用示例账户绘制。导入素材包后，需另行选择并确认壁纸才能得到图示背景。*

[v0.1.9 更新说明](docs/v0.1.9.md)

## [下载 v0.1.9](https://github.com/NeXTELCAS/LonghornShell/releases/tag/v0.1.9)

**从 v0.1.3 起，Longhorn Shell 支持 Windows 10 和 Windows 11。** 免安装版支持简体中文和英文，EXE 未签名。

请先保存工作并退出其他正在运行的 Longhorn Shell。首次体验建议使用测试账户或虚拟机。

1. 打开 Windows **设置 → 系统 → 系统信息**，查看“系统类型”。从 v0.1.9 的发布附件中选择一个文件。

   | 你的设备 | 免安装版文件 |
   | --- | --- |
   | Intel 或 AMD 处理器的 x64 电脑 | [`LonghornShell-v0.1.9-x64.exe`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.9/LonghornShell-v0.1.9-x64.exe) |
   | Windows on Arm，包括 Apple 芯片 Mac 上的 Windows 11 Arm 虚拟机 | [`LonghornShell-v0.1.9-arm64.exe`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.9/LonghornShell-v0.1.9-arm64.exe) |

2. 在下载目录打开 PowerShell，运行 `Get-FileHash .\LonghornShell-v0.1.9-x64.exe -Algorithm SHA256`，与 [SHA256SUMS.txt](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.9/SHA256SUMS.txt) 的对应值核对。Arm 设备请换成对应文件名。
3. 打开下载的 EXE，在 **概览（Overview）** 页切换简体中文或英语。控制中心、设置、属性页和开始菜单主要条目会跟随切换。设置可用两种语言搜索。部分资源管理器和侧边栏文字仍为英文，Windows 系统对话框沿用系统语言。
4. 在 **桌面和窗口** 中点击 **还原 Longhorn 4074** 或 **现代布局**，按钮上方九个勾选框立即更新，也可逐项自定义。下方独立选项保持不变。回到 **概览 → 启动 Longhorn** 即可切换桌面。关闭控制中心不会退出已启动的桌面。

**切回 Windows 桌面** 时，点控制中心的 **恢复 Windows**，或右键单击 Longhorn 任务栏，选择 **退出 Longhorn Shell**。再关闭控制中心和仍打开的 Longhorn 文件夹、设置窗口，就可以删除下载的 EXE。任务栏没有恢复时，请看[恢复步骤与偏好设置](docs/recovery.md)。

## 更新与任务栏

**概览 → 检查并下载更新** 会校验新版的 SHA-256，原地替换当前 EXE 并重启。勾选 **归档旧版 EXE** 可在 `%LOCALAPPDATA%\LonghornShell\Archive Versions` 保留带时间戳的副本，点击 **打开历史版本** 即可查看。启动时自动更新默认关闭。首次打开控制中心会将许可证写到 `%LOCALAPPDATA%\LonghornShell\License\Apache-2.0.md`。

**任务栏** 默认跟随 Windows 的合并设置。可以选择始终合并、已满时合并或从不合并，点击 **跟随当前系统设置** 即可恢复同步。连续点击合并图标可切换同一应用的窗口。可选关闭应用后保留固定图标。Longhorn 在切换前通过 Windows 辅助功能接口读取任务栏顺序，无法匹配时参考固定快捷方式、上次顺序和进程启动时间。部分商店应用可能没有快捷方式，固定项顺序也可能与原生任务栏不同。

## 管理素材包

**可选的 Longhorn 素材包** · [下载 Theme-Longhorn-4074-v0.1.3.zip](https://github.com/NeXTELCAS/LonghornShell-Themes/releases/download/longhorn-4074-v0.1.3/Theme-Longhorn-4074-v0.1.3.zip)（托管于独立的 [LonghornShell-Themes](https://github.com/NeXTELCAS/LonghornShell-Themes) 仓库，该仓库同时收录并欢迎提交第三方制作主题）。导入后，控制中心会显示 **Longhorn 4074**，请核对 24 张壁纸、20 张轮播图、12 张日历月度配图、12 个图标、5 个音效和 13 个 Aero 光标。

使用其他素材包时，控制中心启动后会推荐 4074 原版素材包。点击 **下载** 保存到主题目录，或点 **手动导入 ZIP** 选择已有文件。选择 **暂不使用** 可跳过。勾选 **不再提示** 后，可在 **素材包** 页重新开启推荐。

两种主题均使用 XP 风格四色开始按钮。软件图标保留透明 Aero 旗帜。首次运行默认使用内置 **Jade**。导入素材包需确认，点 **选择壁纸** 并另行确认才会更改壁纸。也可用 **关联文件夹** 读取本地文件，或点 **使用 Jade** 切回内置包。

[导入教程与格式限制](docs/resources.md) · [下载 Jade 模板 ZIP](https://github.com/NeXTELCAS/LonghornShell-Themes/releases/download/jade-v0.1.1/Theme-Jade-v0.1.1.zip) · [浏览与提交第三方主题](https://github.com/NeXTELCAS/LonghornShell-Themes)

**素材包 → 主题管理** 可管理最多 64 个导入或关联的主题。选中后点击 **切换**，也可点 **使用 Jade**。移除非当前主题的记录会保留文件。下载和导入的媒体保存在 `%LOCALAPPDATA%\LonghornShell\Themes`。程序会先校验并复用已有的 4074 素材或缓存 ZIP。点击 **复制 4074 下载链接** 可复制 ZIP 的直链，点击 **下载 Jade ZIP** 可从主题仓库下载并校验模板。旧版下载目录里的 ZIP 手动导入一次即可。

**素材包只在内容更新时更改版本号，并与主程序分仓托管。** 所有官方及社区第三方主题包统一发布在 [LonghornShell-Themes](https://github.com/NeXTELCAS/LonghornShell-Themes) 仓库。Longhorn 4074 素材包已更新至 v0.1.3（新增 13 个原版 Aero 光标），Jade 模板仍为 v0.1.1。

## 启动 Longhorn 后的快捷操作

| 操作 | 体验 |
| --- | --- |
| 按 **Win**，直接输入关键字 | 在双栏开始菜单里查找程序和设置 |
| 将鼠标悬停在侧边栏时钟上 | 展开日历。右键单击磁贴可以调整顺序或移除 |
| **Win+E** | 打开带 Jade 标题栏的 Longhorn 资源管理器 |
| **Ctrl+T**、**Ctrl+Tab**、**Ctrl+W** | 新建、切换、关闭文件夹标签。每个窗口最多六个标签，各自保留浏览历史 |
| **Win+I**，再按 **Ctrl+F** | 按熟悉的 Windows 11 分类搜索设置。部分项目会转到系统原生详情页 |
| **Alt+Tab** / **Win+R** | 玻璃 DWM 缩略图窗口切换器（支持滚轮与卡片关闭）；Build 4074 极光运行对话框 |
| 任务栏中键 / 音量图标滚轮 | 中键点击任务栏按钮快速关闭窗口；在音量图标上滚动鼠标滚轮直接调节系统音量 |
| 侧边栏图片放映悬停控制 | 悬停在轮播磁贴上可上一张 / 暂停 / 下一张；天气与 RSS 每 30 分钟自动后台刷新 |
| 关机对话框按住 **Shift** | 经典 XP/Longhorn 彩蛋：待机按钮自动切换为休眠，支持方向键/Tab/快捷键操作 |

## 会改动哪些地方

启动 Longhorn 桌面后，程序与 Windows 资源管理器同时运行，临时隐藏原任务栏、响应桌面快捷键，并可为标准标题栏应用 Jade 配色。程序会保存偏好设置和本地诊断日志。你主动修改的文件和系统设置在退出后仍然生效。

在控制中心点击 **桌面和窗口**，可以调整玻璃效果、任务栏和开始菜单。免安装版采用自绘图形，也会调用电脑现有的图标和声音。它保留系统原有的启动项、文件夹打开方式、更新策略、登录界面和系统文件。应用自己绘制的标签栏仍保留原样。管理员窗口或虚拟机宿主可能拦截快捷键。

已在 Windows 11 Pro Arm 上测试，包括 x64 转译。原生 x64 电脑、网络驱动器及多显示器仍待验证。

这是 **NeXTELCAS** 制作的独立爱好者项目，与微软没有隶属或赞助关系。Windows 和 Longhorn 名称用于说明适用平台和设计来源。

[反馈问题](docs/feedback.md) · [从源码构建](docs/build.md)

## 参与开发

请先阅读[构建与测试指南](docs/build.md)。提交修复时，请注明 Windows 版本、处理器架构、复现步骤和测试结果。改动桌面行为后，请检查退出时 Windows 任务栏能否恢复。分享截图或日志前请隐去个人信息。

## 开源许可

版权所有 © 2026 NeXTELCAS。项目代码和原创 Jade 包采用 [Apache License 2.0](LICENSE)。Windows、相关商标和系统资源的权利归各自权利人所有。
