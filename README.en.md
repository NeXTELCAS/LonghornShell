# Longhorn Shell

> **Longhorn asset notice · For study and research only.** The optional `Longhorn-4074-v0.1.1.zip` is a fan collection of wallpapers, Sidebar images, icons and sounds from several Longhorn builds. Some icons were extracted from screenshots. Microsoft and other rights holders retain their rights. **Redistribution permission has not been verified.** Apache-2.0 covers the code and original Jade pack. It does not cover this third-party collection. The restored Aero flag in both apps, the four-color Start flag and third-party imagery in previews are also excluded from the code license.

[简体中文](README.md) · [Guides](docs/README.en.md) · [Release notes](docs/v0.1.1.en.md) · [Recovery](docs/recovery.en.md)

Try the two-column Start menu, taskbar, Sidebar and glass windows of Longhorn build 4074 on Windows 11. **Opening either app brings up Longhorn Control. Your desktop stays in place until you choose Start Longhorn.** No installer or administrator rights required.

### Longhorn 4074 · optional pack

![Longhorn leaf wallpaper, original icons and English Settings](docs/longhorn.png)

### Jade · built in

![Jade desktop with Chinese Settings](docs/jade.png)

*Both previews use the v0.1.1 renderer and a sample account. Importing a pack keeps your wallpaper until you select a new one.*

## [Download v0.1.1](https://github.com/NeXTELCAS/LonghornShell/releases/tag/v0.1.1)

**Full release** · Windows 11 · English and Simplified Chinese · Unsigned EXEs

Save your work and exit any running copy before testing. A spare Windows account or virtual machine is recommended.

1. Check **Settings → System → About → System type**. Choose one file from the v0.1.1 release assets.

   | Windows device | Portable download |
   | --- | --- |
   | Intel or AMD, x64-based processor | [`LonghornShell-v0.1.1-x64.zip`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/LonghornShell-v0.1.1-x64.zip) |
   | Windows on Arm, including Windows 11 Arm VMs on Apple silicon | [`LonghornShell-v0.1.1-arm64.zip`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/LonghornShell-v0.1.1-arm64.zip) |

2. Compare the file's SHA-256 with [SHA256SUMS.txt](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/SHA256SUMS.txt). In PowerShell, run `Get-FileHash .\LonghornShell-v0.1.1-x64.zip -Algorithm SHA256` in the download folder. Substitute the Arm filename if needed.
3. Extract the ZIP. Keep **LonghornControl.exe** and **LonghornShell.exe** together. Open **LonghornControl.exe**. In **Overview**, choose English or 简体中文. The setting applies to Longhorn Settings, the control center, property sheets and the main Start menu. Search Settings in either language. Some Explorer and Sidebar text remains English. Windows dialogs follow the system language.
4. In **Desktop and windows**, choose **Restore Longhorn 4074** or **Modern layout**. The nine switches above the buttons update immediately. You can also adjust them individually. The options below keep their values. Return to **Overview → Start Longhorn**. Closing the control center leaves the running desktop active.

**To switch back**, select **Restore Windows** in Longhorn Control or right-click the Longhorn taskbar and choose **Exit Longhorn Shell**. Close the control panel and any remaining Longhorn folder or Settings windows. You can then delete the extracted folder. See [recovery and saved preferences](docs/recovery.en.md) if the taskbar is missing.

## Manage resource packs

**Optional Longhorn pack** · [Download Longhorn-4074-v0.1.1.zip](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/Longhorn-4074-v0.1.1.zip). After importing, check for 24 wallpapers, 20 slides, 12 icons and 5 sounds. The panel labels this selection **Longhorn 4074**.

When another pack is active, Longhorn Control recommends the original 4074 pack. Choose **Download** to save the verified ZIP to Downloads, **Import ZIP...** to select a local archive, or **Not now** to continue. To undo **Do not show again**, enable recommendations in **Resources**.

Both themes use a four-color XP-style Start flag. The application icon stays translucent Aero. **Jade** is built in and used by default. Importing a pack requires confirmation. Select **Choose wallpaper...** separately to change your background. Use **Link folder...** to keep local files in place or **Use Jade** to switch back.

[Import guide and limits](docs/resources.en.md) · [Optional Jade template ZIP](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/Jade-v0.1.1.zip)

## Shortcuts after starting Longhorn

| Try this | What happens |
| --- | --- |
| Press **Win** and start typing | Search programs and settings in the two-column Start menu. |
| Hover over the Sidebar clock | Open the calendar flyout. Right-click a tile to move or remove it. |
| Press **Win+E** | Browse folders in Longhorn Explorer with a Jade title bar. |
| Press **Ctrl+T**, **Ctrl+Tab** or **Ctrl+W** | Open, switch or close a folder tab. Each window supports up to six tabs with separate history. |
| Press **Win+I**, then **Ctrl+F** | Search Settings using the familiar Windows 11 categories. Some options open native Windows pages. |

## What changes

When you start the desktop, the shell runs alongside Windows Explorer. It temporarily hides the standard taskbar, handles desktop shortcuts and can tint standard title bars. It saves preferences and a local diagnostic log. Changes you make yourself to files or Windows settings persist after exit.

Choose **Desktop and windows** in Longhorn Control to adjust glass, the taskbar and the Start menu. The portable edition uses original graphics and can use icons and sounds from Windows. It leaves startup registration, default folder associations, Windows Update policies, sign-in and system files alone. App-drawn tabs keep their own styling. Elevated windows and VM hosts may intercept shortcuts.

Tested on Windows 11 Pro Arm, including x64 emulation. Native x64 PCs, network drives and multi-monitor setups still need testing.

This is an independent fan project by **NeXTELCAS**. Microsoft does not sponsor or endorse it. Windows and Longhorn names identify the platform and design inspiration.

[Report a problem](docs/feedback.en.md) · [Build from source](docs/build.en.md)

## Contributing

Start with the [build and test guide](docs/build.en.md). For a bug fix, include the Windows build, processor architecture, steps to reproduce and what you tested. If you change desktop behavior, check that the Windows taskbar returns when you exit. Remove personal details from screenshots and logs.

## License

Copyright © 2026 NeXTELCAS. The code and original Jade pack are available under the [Apache License 2.0](LICENSE). Windows, its trademarks and system resources belong to their respective rights holders.
