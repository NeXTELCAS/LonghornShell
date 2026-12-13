# Restore the Windows desktop

[简体中文](recovery.md) · [All guides](README.en.md) · [Project](../README.en.md)

Closing the control panel alone leaves the Longhorn desktop running.

1. Open the EXE and choose **Restore Windows**, or right-click the Longhorn taskbar or its notification area icon and choose **Exit Longhorn Shell**. Then close Longhorn Control and any remaining Longhorn folder and Settings windows.
2. If you cannot reach the menu, open Task Manager with **Ctrl+Shift+Esc**. Choose **Run new task**, browse to the portable EXE and add a space followed by `/restore` after the closing quote. Run it as the current user. In PowerShell, run the following command from the download folder.

   ```powershell
   .\LonghornShell-v0.1.0-x64.exe /restore
   ```

3. If the Windows taskbar is still missing, save your work, sign out and sign back in. Check **Settings → Personalization → Taskbar → Taskbar behaviors** and restore your preferred auto-hide setting.

Use the Arm filename for Arm devices. The portable release has no startup registration. If the older installed edition launches at sign-in, it has its own uninstaller.

## Local data

| Purpose | Location |
| --- | --- |
| User preferences | `HKCU\Software\NeXTELCAS\LonghornShell` |
| Session log | `%LOCALAPPDATA%\LonghornShellPortable\LonghornShell.log` |

Deleting the EXE leaves these entries in place. Logs may contain file paths, search queries or account names. Review them before sharing. The recovery command restores the taskbar. It cannot undo file operations or changes you chose in Windows.

The resource folder is stored as `ResourceFolder` under preferences. Select **Longhorn Control → Resource packs → Use Jade** to disconnect it. To change an applied wallpaper, open Windows **Settings → Personalization → Background**.

ZIP imports leave media copies under `%LOCALAPPDATA%\LonghornShellPortable\Packs`. Switching to Jade does not delete them.
