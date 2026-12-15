# Building the portable shell

[简体中文](build.md) · [All guides](README.en.md) · [Project](../README.en.md)

Use a [source checkout](https://github.com/NeXTELCAS/LonghornShell) on macOS with Zig 0.17.1, a POSIX shell and Python 3. Run from the repository root. The portable downloads contain no build scripts.

```sh
sh build.sh
python3 tools/verify.py
python3 tools/audit.py
(cd dist && shasum -a 256 -c SHA256SUMS.txt)
```

The build embeds Jade and LICENSE in both EXEs. Verification checks the PE architecture, GUI subsystem, version, manifest and embedded data. Starting after v0.1.6, theme packs are hosted separately in [LonghornShell-Themes](https://github.com/NeXTELCAS/LonghornShell-Themes), so Shell releases only need the Shell binaries, experimental logon components, and `SHA256SUMS.txt`. If staging locally with a theme archive, run `python3 tools/stage-release.py /path/to/Theme-Longhorn-4074-v0.1.3.zip dist/release`.

Both architectures use **src/LonghornShell.ico**. The renderer in `src/artwork.h` uses native stock icons and draws the decorative backgrounds. No Windows disc or external art pack is needed.

## Preview and manual checks

To render a sample desktop on Windows, run this in the project folder. The renderer uses demo data and writes a bitmap to the specified path.

```powershell
.\dist\LonghornShell-v0.1.6-x64.exe "/preview=$PWD\jade.bmp"
# Optional pack / 可选素材包
.\dist\LonghornShell-v0.1.6-x64.exe "/pack=$PWD\Theme-Longhorn-4074-v0.1.3.zip" "/preview=$PWD\longhorn.bmp"
```

### Repeatable Windows checks

Use a disposable English Windows 11 VM with a clean user profile and default settings. Close other programs and leave the test session in the foreground. Choose the EXE for the test architecture. Keep `Theme-Jade-v0.1.1.zip` beside the EXE for the resource test.

```powershell
$exe = (Resolve-Path .\dist\LonghornShell-v0.1.6-arm64.exe).Path
.\tools\test-control.ps1 -Shell $exe -DisposableVM
.\tools\test-resources.ps1 -Shell $exe
.\tools\test-glass.ps1 -Shell $exe
.\tools\test-desktop.ps1 -Shell $exe -DisposableVM
```

The resource check extracts the sample into a temporary folder and checks missing paths, corrupt files and the four media types without saving preferences. The glass test checks four rendering scales, window alpha values and property pages. Empty or timed-out This PC and Windows folder listings fail the capture. To test the alternate appearance, open **Longhorn Control → Desktop and windows**. Select **Clear**, enable **Translucent folder panes** and **Dark glass when maximized**, then clear **Transparent Settings**. Close the test windows and run `./tools/test-glass.ps1 -Shell $exe -Extended -OpaqueSettings`. Restore the default options before repeating the baseline test.

The desktop test sends real input to the foreground session. It verifies that opening the control panel twice keeps the Windows taskbar visible, exercises Start Longhorn and Restore Windows, then uses `/start` to launch the shell explicitly. It checks shortcut routing, times tab switches, opens System32, tests rename and change notifications in a temporary directory, and closes the test windows. It tests normal exit, then forcibly stops a fresh shell process and uses `/restore`. Keep the VM idle while it runs. Use the [recovery instructions](recovery.en.md) if the test is interrupted.

### Manual checks

Before a release, test on Windows 11 x64 and ARM64 using a separate user account.

- Record the original auto-hide setting. Open the EXE without elevation. Verify the Windows taskbar remains visible, then click **Start Longhorn**.
- Try Win+E, Ctrl+T, Ctrl+Tab, Ctrl+W and opening a real local folder.
- Check Win+I, Ctrl+F and the Settings glass option under **Desktop and windows**.
- Check the exit menu with the Sidebar both visible and hidden. Verify that Windows shortcuts, title bars and taskbar auto-hide return to their previous state.
- Test `/restore` and a second launch. Confirm that signing in again does not launch the portable shell automatically.
- Follow the [import guide](resources.en.md), cancel the picker, preview a wallpaper, check live refresh and switch back to Jade. Verify that original files are unchanged.

The control test uses 100%, 125%, 150% and 200% render scales. It checks four tabs, the nine visible preset switches and live language changes. It restores test preferences when finished. These tests leave the system DPI unchanged. Check mixed-DPI displays separately.

## Check the original pack prompt

1. Open Longhorn Control with Jade active. Choose Not now. The prompt should return on the next launch. Check Do not show again and dismiss it. Reopen the app and expect Overview. Re-enable recommendations in Resources.
2. On a connected test machine, choose Download. Compare the ZIP in Themes to the published SHA-256. Decline import and check that the current pack and wallpaper stay unchanged. Import the same ZIP manually and confirm. Reopen the app and check that it recognizes 4074 and skips the prompt.
3. Check for the four-color Start flag with 4074 and built-in Jade. Both architectures should keep the transparent Aero icon. The URL and SHA-256 are pinned in `src/theme_download.h`. When replacing the pack, check the file length, archive digest and media digest together.
