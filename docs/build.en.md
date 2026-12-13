# Building the portable shell

[简体中文](build.md) · [All guides](README.en.md) · [Project](../README.en.md)

The native Win32 application builds on macOS with Zig 0.17.1, a POSIX shell and Python 3. Run from the repository root.

```sh
sh build.sh
python3 tools/verify.py
(cd dist && shasum -a 256 -c SHA256SUMS.txt)
```

The build generates the Jade ZIP with `tools/sample-pack.py`, embeds it in the x64 and ARM64 executables and writes `dist/SHA256SUMS.txt`. Verification checks the PE target, GUI subsystem, version, manifest, selected strings and checksums. It cannot confirm desktop behavior.

The application icon is included in source. To regenerate it, run `node tools/icon.mjs`. The renderer in `src/artwork.h` uses native stock icons and draws the decorative backgrounds. No Windows disc or external art pack is needed.

## Preview and manual checks

To generate the README scene on Windows, run this in the project folder. The renderer uses demo data and writes a bitmap to the specified path.

```powershell
.\dist\LonghornShell-v0.1.0-x64.exe "/preview=$PWD\preview.bmp"
```

### Repeatable Windows checks

Use a disposable English Windows 11 VM with a clean user profile and default settings. Close other programs and leave the test session in the foreground. Choose the EXE for the test architecture.

```powershell
$exe = (Resolve-Path .\dist\LonghornShell-v0.1.0-arm64.exe).Path
.\tools\test-resources.ps1 -Shell $exe
.\tools\test-glass.ps1 -Shell $exe
.\tools\test-desktop.ps1 -Shell $exe -DisposableVM
```

The resource check extracts the sample into a temporary folder and checks missing paths, corrupt files and the four media types without saving preferences. The glass test checks four rendering scales, window alpha values and property pages. Empty or timed-out This PC and Windows folder listings fail the capture. To test the alternate appearance, turn on both folder glass options and turn off Settings glass in Longhorn Control. Exit the shell, then repeat the glass command with `-Extended -OpaqueSettings`.

The desktop test sends real input to the foreground session. It verifies that opening the control panel twice keeps the Windows taskbar visible, exercises Start Longhorn and Restore Windows, then uses `/start` to launch the shell explicitly. It checks shortcut routing, times tab switches, opens System32, tests rename and change notifications in a temporary directory, and closes the test windows. It tests normal exit, then forcibly stops its second shell process and uses `/restore`. Keep the VM idle while it runs. Use the [recovery instructions](recovery.en.md) if the test is interrupted.

### Manual checks

Before a release, test on Windows 11 x64 and ARM64 using a separate user account.

- Record the original auto-hide setting. Start the EXE without elevation.
- Try Win+E, Ctrl+T, Ctrl+Tab, Ctrl+W and opening a real local folder.
- Check Win+I, Ctrl+F and the independent Settings glass switch in Longhorn Control.
- Check the exit menu with the Sidebar both visible and hidden. Verify that Windows shortcuts, title bars and taskbar auto-hide return to their previous state.
- Test `/restore` and a second launch. Confirm that signing in again does not launch the portable shell automatically.

- Follow the [import guide](resources.en.md), cancel the picker, preview a wallpaper, check live refresh and switch back to Jade. Verify that original files are unchanged.
