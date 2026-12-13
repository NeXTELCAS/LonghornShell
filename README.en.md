# Longhorn Shell

[简体中文](README.md) · [Guides](docs/README.en.md) · [Release notes](docs/v0.1.0.en.md) · [Recovery](docs/recovery.en.md)

Try the two-column Start menu, taskbar, Sidebar and glass windows of Longhorn build 4074 on Windows 11. **Double-clicking the EXE opens Longhorn Control and leaves the Windows desktop unchanged.** No installation or administrator rights required.

![Longhorn Shell showing the two-column Start menu, glass Settings window and Sidebar with an analog clock](docs/desktop.png)

*Rendered by an earlier preview with sample account data and a demo background. The new default Start icon is a teal star. Your desktop keeps its own wallpaper.*

## [Download v0.1.0](https://github.com/NeXTELCAS/LonghornShell/releases/tag/v0.1.0)

**Full release** · Windows 11 · English and Chinese control panel · English desktop · Unsigned binaries

Save your work and exit any running copy before testing. A spare Windows account or virtual machine is recommended.

1. Check **Settings → System → About → System type**. Choose one file from the v0.1.0 release assets.

   | Windows device | Portable download |
   | --- | --- |
   | Intel or AMD, x64-based processor | [`LonghornShell-v0.1.0-x64.exe`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/LonghornShell-v0.1.0-x64.exe) |
   | Windows on Arm, including Windows 11 Arm VMs on Apple silicon | [`LonghornShell-v0.1.0-arm64.exe`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/LonghornShell-v0.1.0-arm64.exe) |

2. Compare the file's SHA-256 with [SHA256SUMS.txt](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/SHA256SUMS.txt). In PowerShell, run `Get-FileHash .\LonghornShell-v0.1.0-x64.exe -Algorithm SHA256` in the download folder. Substitute the Arm filename if needed.
3. Open the EXE. Configure the desktop and shortcuts in **Longhorn Control**, then click **Start Longhorn** when ready. Closing the panel leaves a running shell active. Reopen the EXE to access the controls at any time.

**To switch back**, select **Restore Windows** in Longhorn Control or right-click the Longhorn taskbar and choose **Exit Longhorn Shell**. Close any remaining Longhorn folder or Settings windows separately. You can then delete the EXE. See [recovery and saved preferences](docs/recovery.en.md) if the taskbar is missing.

## Manage resource packs

**Jade** is built in and active by default. It adds a teal Start icon, two Sidebar slides and a menu chime. Existing custom selections and your Windows wallpaper are preserved.

Open **Longhorn Control → Resource packs**. Use **Import ZIP...** to load an archive directly or **Link folder...** to use local files in place. Icons, slides and sounds refresh immediately. Select **Wallpaper...** to preview and confirm a background separately or **Use Jade** to return to the built-in pack.

[Import guide and limits](docs/resources.en.md) · [Optional Jade template ZIP](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/Jade-v0.1.0.zip)

### Optional Longhorn pack

[Longhorn-4074-v0.1.0.zip](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/Longhorn-4074-v0.1.0.zip) contains 24 backgrounds, 20 slides, 12 icons and 5 sounds from multiple Longhorn builds, including icons extracted from screenshots. Import the ZIP in Longhorn Control. Microsoft and other rights holders retain ownership. The project’s Apache-2.0 license excludes this third-party collection. Redistribution permission has not been verified.

## Explore the desktop

| Try this | What happens |
| --- | --- |
| Press **Win** and start typing | Search programs and settings in the two-column Start menu. |
| Hover over the Sidebar clock | Open the calendar flyout. Right-click a tile to move or remove it. |
| Press **Win+E** | Browse folders in Longhorn Explorer with a Jade title bar. |
| Press **Ctrl+T**, **Ctrl+Tab** or **Ctrl+W** | Open, switch or close a folder tab. Each window supports up to six tabs with separate history. |
| Press **Win+I**, then **Ctrl+F** | Search Settings using the familiar Windows 11 categories. Some options open native Windows pages. |

## What changes

The shell runs alongside Windows Explorer. It temporarily hides the standard taskbar, handles desktop shortcuts and can tint standard title bars. It saves preferences and a local diagnostic log. Changes you make yourself to files or Windows settings persist after exit.

The portable edition uses stock icons and sounds from your PC, original graphics and a built-in settings page. It leaves startup registration, default folder associations, Windows Update policies, sign-in and system files alone. App-drawn tabs keep their own styling. Elevated windows and VM hosts may intercept shortcuts.

Tested on Windows 11 Pro Arm, including x64 emulation. Native x64 PCs, network drives and multi-monitor setups still need testing.

This is an independent fan project by **NeXTELCAS**. Microsoft does not sponsor or endorse it. Windows and Longhorn names identify the platform and design inspiration.

[Report a problem](docs/feedback.en.md) · [Build from source](docs/build.en.md)

## Contributing

Start with the [build and test guide](docs/build.en.md). For a bug fix, include the Windows build, processor architecture, steps to reproduce and what you tested. If you change desktop behavior, check that the Windows taskbar returns when you exit. Remove personal details from screenshots and logs.

## License

Copyright © 2026 NeXTELCAS. Longhorn Shell is distributed under the [Apache License 2.0](LICENSE). Microsoft retains its rights to Windows, its trademarks and system resources. Apache-2.0 covers the project code and original Jade pack.
