# Restore the Windows desktop

[简体中文](recovery.md) · [All guides](README.en.md) · [Project](../README.en.md)

Closing the control panel alone leaves the Longhorn desktop running.

On ARM64 substitute `LonghornShell-arm64.exe` in the examples below.

1. Open **LonghornShell-x64.exe** and choose **Restore Windows**, or right-click the Longhorn taskbar or its notification area icon and choose **Exit Longhorn Shell**. Then close Longhorn Control and any remaining Longhorn folder and Settings windows.
2. If you cannot reach the menu, open Task Manager with **Ctrl+Shift+Esc**. Choose **Run new task**, browse to **LonghornShell-x64.exe** and add a space followed by `/restore` after the closing quote. Run it as the current user. In PowerShell, run the following command from the download folder.

   ```powershell
   .\LonghornShell-x64.exe /restore
   ```

3. If the Windows taskbar is still missing, save your work, sign out and sign back in. Check **Settings → Personalization → Taskbar → Taskbar behaviors** and restore your preferred auto-hide setting.

The portable release has no startup registration. If the older installed edition launches at sign-in, it has its own uninstaller.

## Local data

| Purpose | Location |
| --- | --- |
| User preferences | `HKCU\Software\NeXTELCAS\LonghornShell` |
| Session log | `%LOCALAPPDATA%\LonghornShellPortable\LonghornShell.log` |

Deleting the application folder leaves these entries in place. Logs may contain file paths, search queries or account names. Review them before sharing. The recovery command restores the taskbar. It cannot undo file operations or changes you chose in Windows.

The resource folder is stored as `ResourceFolder` under preferences. Select **Longhorn Control → Resources → Use Jade** to disconnect it. To change an applied wallpaper, open Windows **Settings → Personalization → Background**.

ZIP imports leave media copies under `%LOCALAPPDATA%\LonghornShell\Themes`. Switching to Jade does not delete them.

## Updates and taskbar

**Overview → Check & download** saves a newer EXE for your architecture in `%LOCALAPPDATA%\LonghornShell\Updates` after checking its SHA-256. Automatic checks at launch are off by default. Restore Windows and close Longhorn before opening the new EXE. The license is written to `%LOCALAPPDATA%\LonghornShell\License\Apache-2.0.md` on first launch.

**Taskbar** follows Windows grouping by default. Choose always, when full or never, or click **Follow Windows** to resume following changes. Click a combined icon repeatedly to cycle windows. You can keep pinned icons visible after closing an app. Longhorn reads the taskbar order through Windows UI Automation before switching desktops. Unmatched apps use pinned shortcuts, saved order and process start times. Windows may omit packaged apps or expose shortcuts in a different order from the native bar.
