# 构建与测试

[English](build.en.md) · [文档目录](README.md) · [项目首页](../README.md)

已在 macOS 上使用 Zig 0.17.1、POSIX shell 和 Python 3 验证。请先获取[项目源码](https://github.com/NeXTELCAS/LonghornShell)，在仓库根目录执行以下命令。免安装下载包不含构建脚本。

```sh
sh build.sh
python3 tools/verify.py
python3 tools/audit.py
(cd dist && shasum -a 256 -c SHA256SUMS.txt)
```

构建会将 Jade 和 LICENSE 嵌入两个架构的 EXE。校验脚本检查 PE 架构、图形子系统、版本、清单及嵌入数据。发布时请保留 SHA256SUMS.txt 首行版本信息供更新程序读取，并追加可选 4074 ZIP 的校验值。

两个架构使用仓库中的 **src/LonghornShell.ico**。程序从当前系统获取常用图标，并通过 `src/artwork.h` 绘制背景。构建无需 Windows 镜像或外部素材。

正式发布时，用 `python3 tools/stage-release.py /path/to/Theme-Longhorn-4074-v0.1.1.zip dist/release` 将程序、主题和校验清单收集到新目录。请上传全部五个文件，保持两个 EXE 的名称不变，保证首页 Latest 直链有效。

## 生成预览图

在 Windows 的项目目录中运行以下命令，用示例数据生成 BMP 预览图。

```powershell
.\dist\LonghornShell-x64.exe "/preview=$PWD\jade.bmp"
# Optional pack / 可选素材包
.\dist\LonghornShell-x64.exe "/pack=$PWD\Theme-Longhorn-4074-v0.1.1.zip" "/preview=$PWD\longhorn.bmp"
```

## Windows 自动化测试

使用可随时还原的英文 Windows 11 虚拟机和干净的默认用户配置。关闭其他应用，测试期间保持虚拟机前台空闲。按架构替换文件名，并把示例 ZIP 与 EXE 放在同一目录。

```powershell
$exe = (Resolve-Path .\dist\LonghornShell-arm64.exe).Path
.\tools\test-control.ps1 -Shell $exe -DisposableVM
.\tools\test-resources.ps1 -Shell $exe
.\tools\test-glass.ps1 -Shell $exe
.\tools\test-desktop.ps1 -Shell $exe -DisposableVM
```

1. 素材测试在临时目录解压示例包，检查四类素材、损坏文件、缺失路径和偏好设置是否保持不变。
2. 玻璃测试覆盖四档缩放、窗口透明度和属性页。“此电脑”或 Windows 目录内容为空、读取超时都会判定失败。要测试扩展效果，打开 **控制中心 → 桌面和窗口**。选择 **透明**，勾选 **半透明文件夹和控制面板** 和 **最大化时使用深色玻璃**，取消勾选 **透明设置窗口**。关闭测试窗口，执行 `./tools/test-glass.ps1 -Shell $exe -Extended -OpaqueSettings`。重跑基础测试前请恢复默认选项。
3. 桌面测试先检查双击和重复打开控制中心时 Windows 任务栏保持可见，再测试“启动 Longhorn”和“恢复 Windows”。自动化可用 `/start` 显式启动桌面。测试会发送真实按键，检查快捷键、标签切换、System32 浏览、临时文件改名与变更通知。它会检查正常退出，再重新启动一个测试进程并强制停止，用 `/restore` 恢复桌面。测试中断时请参考[恢复指南](recovery.md)。

## 手动复查

- 在独立账户记录任务栏自动隐藏状态，使用普通权限打开 EXE。确认 Windows 任务栏仍可见，再点击 **启动 Longhorn**。分别验证原生 x64 与 ARM64。
- 测试 Win+E、Ctrl+T、Ctrl+Tab、Ctrl+W 和本地文件夹浏览。检查 Win+I、Ctrl+F 及 **桌面和窗口** 中的设置窗口透明开关。
- 按[导入指南](resources.md)取消一次选择，再直接导入 ZIP，预览壁纸，检查即时刷新，切回 Jade 并确认原文件未变。
- 分别在侧边栏开启和关闭时退出，确认快捷键、标题栏和任务栏恢复。复查 `/restore`、重复启动和重新登录后无自动启动。

控制中心测试以 100%、125%、150%、200% 四档渲染比例检查四个页签、预设上方九个勾选框和语言实时切换，结束时恢复测试偏好。测试不会修改系统 DPI。多显示器混合缩放需另行复查。

## 复查原版包推荐

1. 使用 Jade 启动控制中心。点“暂不使用”，重新打开后应再次提示。勾选“不再提示”并关闭，再次启动应直接显示概览。在“素材包”页重新开启推荐。
2. 在联网的测试机点击下载，核对主题目录中的 ZIP 与发布页 SHA-256 一致。拒绝导入，确认原素材选择和壁纸不变。再从手动导入入口选择已下载的包，确认应用。重开后应识别 4074 并跳过推荐。
3. 检查 4074 和内置 Jade 均显示四色开始标志。程序图标应保留透明 Aero 旗帜。下载地址及 SHA-256 固定在 `src/theme_download.h`，如替换素材包，请同步核对文件长度、压缩包和媒体内容摘要。
