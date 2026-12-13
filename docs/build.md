# 构建与测试

[English](build.en.md) · [文档目录](README.md) · [项目首页](../README.md)

已在 macOS 上使用 Zig 0.17.1、POSIX shell 和 Python 3 验证。请从仓库根目录执行以下命令。

```sh
sh build.sh
python3 tools/verify.py
(cd dist && shasum -a 256 -c SHA256SUMS.txt)
```

脚本先用 `tools/sample-pack.py` 生成 Jade ZIP，再将它作为资源编入 x64 与 ARM64 的免安装 EXE，并在 `dist` 中写入 SHA-256 清单。验证脚本检查 PE 架构、图形子系统、版本、应用清单、关键字符串及校验值。桌面交互需要在 Windows 中另测。

仓库已包含程序图标。如需重新生成，请运行 `node tools/icon.mjs`。程序从当前系统获取常用图标，并通过 `src/artwork.h` 绘制背景。构建无需 Windows 镜像或外部素材。

## 生成预览图

在 Windows 的项目目录中运行以下命令，用示例数据生成 BMP 预览图。

```powershell
.\dist\LonghornShell-v0.1.0-x64.exe "/preview=$PWD\preview.bmp"
```

## Windows 自动化测试

使用可随时还原的英文 Windows 11 虚拟机和干净的默认用户配置。关闭其他应用，测试期间保持虚拟机前台空闲。按架构替换文件名，并把示例 ZIP 与 EXE 放在同一目录。

```powershell
$exe = (Resolve-Path .\dist\LonghornShell-v0.1.0-arm64.exe).Path
.\tools\test-resources.ps1 -Shell $exe
.\tools\test-glass.ps1 -Shell $exe
.\tools\test-desktop.ps1 -Shell $exe -DisposableVM
```

1. 素材测试在临时目录解压示例包，检查四类素材、损坏文件、缺失路径和偏好设置是否保持不变。
2. 玻璃测试覆盖四档缩放、窗口透明度和属性页。“此电脑”或 Windows 目录内容为空、读取超时都会判定失败。另测时在 Longhorn Control 中开启两项文件夹透明选项并关闭设置透明，退出后再运行玻璃测试，加上 `-Extended -OpaqueSettings`。
3. 桌面测试先检查双击和重复打开控制中心时 Windows 任务栏保持可见，再测试“启动 Longhorn”和“恢复 Windows”。自动化可用 `/start` 显式启动桌面。测试会发送真实按键，检查快捷键、标签切换、System32 浏览、临时文件改名与变更通知。它会检查正常退出，再强制停止第二次启动的测试进程，用 `/restore` 恢复桌面。测试中断时请参考[恢复指南](recovery.md)。

## 手动复查

- 在独立账户记录任务栏自动隐藏状态，使用普通权限启动。分别验证原生 x64 与 ARM64。
- 测试 Win+E、Ctrl+T、Ctrl+Tab、Ctrl+W 和本地文件夹浏览。检查 Win+I、Ctrl+F 及设置透明开关。
- 按[导入指南](resources.md)取消一次选择，再直接导入 ZIP，预览壁纸，检查即时刷新，切回 Jade 并确认原文件未变。
- 分别在侧边栏开启和关闭时退出，确认快捷键、标题栏和任务栏恢复。复查 `/restore`、重复启动和重新登录后无自动启动。
