# Longhorn Shell

[简体中文](README.md) · [Guides](docs/README.en.md) · [Release notes](docs/v0.1.1.en.md) · [Recovery](docs/recovery.en.md)

Bring the look of Windows Longhorn build 4074 to Windows 11. Run one EXE to try the Start menu, dark taskbar, Sidebar and glass windows. No installation or administrator access required.

![Longhorn Shell showing the two-column Start menu, glass Settings window and Sidebar with an analog clock](docs/desktop.png)

*Rendered by v0.1.0 with sample account data and a demo background. Your desktop keeps its own wallpaper.*

## [Download v0.1.1](https://github.com/NeXTELCAS/LonghornShell/releases/tag/v0.1.1)

**Public preview** · Windows 11 · English interface · Unsigned binaries

Save your work first. For an initial test, use a spare Windows account or a virtual machine. If another version of Longhorn Shell is running, exit it first.

1. Check **Settings → System → About → System type**. Choose one file from the v0.1.1 release assets.

   | Windows device | Portable download |
   | --- | --- |
   | Intel or AMD, x64-based processor | [`LonghornShell-v0.1.1-x64.exe`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/LonghornShell-v0.1.1-x64.exe) |
   | Windows on Arm, including Windows 11 Arm VMs on Apple silicon | [`LonghornShell-v0.1.1-arm64.exe`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/LonghornShell-v0.1.1-arm64.exe) |

2. Compare the file's SHA-256 with [SHA256SUMS.txt](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/SHA256SUMS.txt). In PowerShell, run `Get-FileHash .\LonghornShell-v0.1.1-x64.exe -Algorithm SHA256` in the download folder. Substitute the Arm filename if needed.
3. Double-click the EXE. The Windows taskbar gives way to the Longhorn taskbar. Open **Start → Longhorn Control** to adjust glass, shortcuts and desktop components.

**To switch back**, right-click the Longhorn taskbar and choose **Exit Longhorn Shell**. Close any remaining Longhorn folder or Settings windows separately. You can then delete the EXE. See [recovery and saved preferences](docs/recovery.en.md) if the taskbar is missing.

## Optional Jade sample pack

[Download Jade](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/Jade-Sample-v0.1.1.zip) · [Import guide and folder layout](docs/resources.en.md)

Extract the ZIP and open **Start → Longhorn Control → Import Longhorn Resources**. Select the **Jade** folder. Preview wallpapers in **Personalization**. Close Longhorn windows and restart the shell to refresh icons, slides and sounds. Choose **Use defaults** to disconnect the folder. A wallpaper you apply stays in Windows until you change it.

### Why are original Longhorn assets missing?

We have no confirmed permission to redistribute the original wallpapers, artwork, icons or sounds. [Microsoft’s guidelines](https://www.microsoft.com/en-us/legal/intellectualproperty/copyright/permissions) restrict the use of prerelease screenshots and product icons. A copy on a wiki does not establish a license to bundle it with software. Apache-2.0 covers our own contributions and the original Jade sample. You can import trusted local files you have permission to use without uploading them.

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

Copyright © 2026 NeXTELCAS. Longhorn Shell is distributed under the [Apache License 2.0](LICENSE). Microsoft retains its rights to Windows, its trademarks and system resources. The Windows operating system and original Longhorn assets are not distributed with this project.
