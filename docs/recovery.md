# 恢复 Windows 桌面

[English](recovery.en.md) · [文档目录](README.md) · [项目首页](../README.md)

只关闭控制中心不会退出已启动的 Longhorn 桌面。

1. 双击 **LonghornControl.exe**，选择 **恢复 Windows**，或右键单击 Longhorn 任务栏或通知区域中的 Longhorn 图标，选择 **退出 Longhorn Shell**。然后关闭控制中心及剩余的 Longhorn 文件夹和设置窗口。
2. 找不到退出入口时，按 **Ctrl+Shift+Esc** 打开任务管理器，选择“运行新任务”。浏览并选中**LonghornShell.exe**，在路径末尾的引号后加一个空格和 `/restore`，以当前用户运行。也可在解压目录的 PowerShell 里执行以下命令。

   ```powershell
   .\LonghornShell.exe /restore
   ```

3. 如果仍然没有任务栏，请先保存工作，再注销并重新登录。在 **设置 → 个性化 → 任务栏 → 任务栏行为** 中检查自动隐藏选项。

免安装版不添加启动项。如果重新登录后旧安装版自动启动，需要使用旧版自己的卸载程序处理。

## 本地数据

| 用途 | 位置 |
| --- | --- |
| 当前用户偏好 | `HKCU\Software\NeXTELCAS\LonghornShell` |
| 会话日志 | `%LOCALAPPDATA%\LonghornShellPortable\LonghornShell.log` |

删除程序文件夹 后，上述数据会保留。日志可能包含路径、搜索词和账户名，请检查后再分享。恢复命令处理任务栏，你主动执行的文件操作或系统设置改动需要自行还原。

素材目录记录在偏好设置的 `ResourceFolder` 中。选择 **Longhorn 控制中心 → 素材包 → 使用 Jade** 可断开关联。要更换已应用的壁纸，请打开 Windows **设置 → 个性化 → 背景**。

ZIP 导入的媒体副本保存在 `%LOCALAPPDATA%\LonghornShellPortable\Packs`。切回 Jade 后仍会保留。
