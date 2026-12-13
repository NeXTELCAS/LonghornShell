# Restore the Windows desktop / 恢复 Windows 桌面

## English

1. Right-click the Longhorn taskbar or its notification area icon and choose **Exit Longhorn Shell**. Close any remaining folder and Settings windows.
2. If you cannot reach the menu, open Task Manager with **Ctrl+Shift+Esc**. Choose **Run new task**, browse to the portable EXE and add a space followed by `/restore` after the closing quote. Run it as the current user. Example command in PowerShell, from the download folder:

   ```powershell
   .\LonghornShell-v0.1.0-x64.exe /restore
   ```

3. If the Windows taskbar is still missing, save your work, sign out and sign back in. Check **Settings → Personalization → Taskbar → Taskbar behaviors** and restore your preferred auto-hide setting.

Use the Arm filename for Arm devices. The portable release has no startup registration. If the older installed edition launches at sign-in, it has its own uninstaller.

## 简体中文

1. 右键单击 Longhorn 任务栏或通知区域中的 Longhorn 图标，选择 **Exit Longhorn Shell**。再关闭剩余的文件夹和设置窗口。
2. 找不到退出入口时，按 **Ctrl+Shift+Esc** 打开任务管理器，选择“运行新任务”。浏览并选中免安装 EXE，在路径末尾的引号后加一个空格和 `/restore`，以当前用户运行。也可在下载目录的 PowerShell 里执行上面的命令。Arm 设备请换成 Arm 版文件名。
3. 如果仍然没有任务栏，请先保存工作，再注销并重新登录。在 **设置 → 个性化 → 任务栏 → 任务栏行为** 中检查自动隐藏选项。

免安装版不添加启动项。如果重新登录后旧安装版自动启动，需要使用旧版自己的卸载程序处理。

## Local data / 本地数据

| Purpose / 用途 | Location / 位置 |
| --- | --- |
| User preferences / 当前用户偏好 | `HKCU\Software\NeXTELCAS\LonghornShell` |
| Session log / 会话日志 | `%LOCALAPPDATA%\LonghornShellPortable\LonghornShell.log` |

Deleting the EXE leaves these entries in place. Logs may contain file paths, search queries or account names. Review them before sharing. The recovery command restores the taskbar. It cannot undo file operations or changes you chose in Windows.

删除 EXE 后，上述数据会保留。日志可能包含路径、搜索词和账户名，请检查后再分享。恢复命令处理任务栏，你主动执行的文件操作或系统设置改动需要自行还原。
