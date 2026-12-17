# Longhorn Shell

> **Longhorn asset notice · For study and research only.** The optional `Theme-Longhorn-4074-v0.1.3.zip` is a fan collection of wallpapers, Sidebar images, icons and sounds from several Longhorn builds. Some icons were extracted from screenshots. Microsoft and other rights holders retain their rights. **Redistribution permission has not been verified.** Apache-2.0 covers the code and original Jade pack. It does not cover this third-party collection. The restored Aero flag, the four-color Start flag and third-party imagery in previews are also excluded from the code license.

[![Download Windows x64](https://img.shields.io/badge/Download-Windows%20x64-518AF7?style=for-the-badge&logo=github&logoColor=white&labelColor=202432)](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.9/LonghornShell-v0.1.9-x64.exe)  [![Download Windows arm64](https://img.shields.io/badge/Download-Windows%20arm64-518AF7?style=for-the-badge&logo=github&logoColor=white&labelColor=202432)](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.9/LonghornShell-v0.1.9-arm64.exe)

[简体中文](README.md) · [Guides](docs/README.en.md) · [Themes repo](https://github.com/NeXTELCAS/LonghornShell-Themes) · [Release notes](https://github.com/NeXTELCAS/LonghornShell/releases/tag/v0.1.9) · [Recovery](docs/recovery.en.md)

Try the two-column Start menu, taskbar, Sidebar and glass windows of Longhorn build 4074 on Windows 10 and Windows 11. **Opening the EXE brings up Longhorn Control. Your desktop stays in place until you choose Start Longhorn.** No installer or administrator rights required.

### Longhorn 4074 · optional pack

![Longhorn leaf wallpaper, original icons and English Settings](docs/longhorn.png)

### Jade · built in

![Jade desktop with Chinese Settings](docs/jade.png)

*Both previews use the v0.1.2 renderer and a sample account. Importing a pack keeps your wallpaper until you select a new one.*

[v0.1.9 release notes](docs/v0.1.9.en.md)

## [Download v0.1.9](https://github.com/NeXTELCAS/LonghornShell/releases/tag/v0.1.9)

**Starting with v0.1.3, Longhorn Shell supports Windows 10 and Windows 11.** The portable EXEs are unsigned and available in English and Simplified Chinese.

Save your work and exit any running copy before testing. A spare Windows account or virtual machine is recommended.

1. Check **Settings → System → About → System type**. Choose one file from the v0.1.9 release assets.

   | Windows device | Portable download |
   | --- | --- |
   | Intel or AMD, x64-based processor | [`LonghornShell-v0.1.9-x64.exe`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.9/LonghornShell-v0.1.9-x64.exe) |
   | Windows on Arm, including Windows 11 Arm VMs on Apple silicon | [`LonghornShell-v0.1.9-arm64.exe`](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.9/LonghornShell-v0.1.9-arm64.exe) |

2. Compare the file's SHA-256 with [SHA256SUMS.txt](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.9/SHA256SUMS.txt). In PowerShell, run `Get-FileHash .\LonghornShell-v0.1.9-x64.exe -Algorithm SHA256` in the download folder. Substitute the Arm filename if needed.
3. Open the downloaded EXE. In **Overview**, choose English or 简体中文. The setting applies to Longhorn Settings, the control center, property sheets and the main Start menu. Search Settings in either language. Some Explorer and Sidebar text remains English. Windows dialogs follow the system language.
4. In **Desktop and windows**, choose **Restore Longhorn 4074** or **Modern layout**. The nine switches above the buttons update immediately. You can also adjust them individually. The options below keep their values. Return to **Overview → Start Longhorn**. Closing the control center leaves the running desktop active.

**To switch back**, select **Restore Windows** in Longhorn Control or right-click the Longhorn taskbar and choose **Exit Longhorn Shell**. Close the control panel and any remaining Longhorn folder or Settings windows. You can then delete the downloaded EXE. See [recovery and saved preferences](docs/recovery.en.md) if the taskbar is missing.

## Updates and taskbar

**Overview → Check & download** verifies the update against its SHA-256, replaces the current EXE at the same path, and restarts Longhorn Shell. Choose **Archive previous EXE** to keep a dated copy in `%LOCALAPPDATA%\LonghornShell\Archive Versions`. **Open archives** opens that folder. Automatic updates at startup are off by default. The license is written to `%LOCALAPPDATA%\LonghornShell\License\Apache-2.0.md` on first launch.

**Taskbar** follows Windows grouping by default. Choose always, when full or never, or click **Follow Windows** to resume following changes. Click a combined icon repeatedly to cycle windows. You can keep pinned icons visible after closing an app. Longhorn reads the taskbar order through Windows UI Automation before switching desktops. Unmatched apps use pinned shortcuts, saved order and process start times. Windows may omit packaged apps or expose shortcuts in a different order from the native bar.

## Manage resource packs

**Optional Longhorn pack** · [Download Theme-Longhorn-4074-v0.1.3.zip](https://github.com/NeXTELCAS/LonghornShell-Themes/releases/download/longhorn-4074-v0.1.3/Theme-Longhorn-4074-v0.1.3.zip) (hosted in the dedicated [LonghornShell-Themes](https://github.com/NeXTELCAS/LonghornShell-Themes) repository, which also welcomes third-party community themes). After importing, check for 24 wallpapers, 20 slides, 12 monthly calendar images, 12 icons, 5 sounds and 13 Aero cursors. The panel labels this selection **Longhorn 4074**.

When another pack is active, Longhorn Control recommends the original 4074 pack. Choose **Download** to save the verified ZIP to Themes, **Import ZIP...** to select a local archive, or **Not now** to continue. To undo **Do not show again**, enable recommendations in **Resources**.

Both themes use a four-color XP-style Start flag. The application icon stays translucent Aero. **Jade** is built in and used by default. Importing a pack requires confirmation. Select **Choose wallpaper...** separately to change your background. Use **Link folder...** to keep local files in place or **Use Jade** to switch back.

[Import guide and limits](docs/resources.en.md) · [Optional Jade template ZIP](https://github.com/NeXTELCAS/LonghornShell-Themes/releases/download/jade-v0.1.1/Theme-Jade-v0.1.1.zip) · [Browse & submit community themes](https://github.com/NeXTELCAS/LonghornShell-Themes)

**Resources → Theme manager** keeps up to 64 imported or linked themes. Select one and choose **Switch**, or choose **Use Jade**. Forgetting an inactive theme keeps its files. Downloads and imported media are stored in `%LOCALAPPDATA%\LonghornShell\Themes`. The app checks saved 4074 media or the cached ZIP before downloading. **Copy 4074 download link** copies the direct ZIP URL. **Download Jade ZIP** gets a verified copy of the template from LonghornShell-Themes. If you have an older ZIP in Downloads, import it once.

**Pack versions change only when their content changes, and packs are hosted separately from the app.** Official and third-party community packs live in [LonghornShell-Themes](https://github.com/NeXTELCAS/LonghornShell-Themes). The Longhorn 4074 pack is now v0.1.3 (adding 13 authentic Aero cursors). The Jade template remains at v0.1.1.

## Shortcuts after starting Longhorn

| Try this | What happens |
| --- | --- |
| Press **Win** and start typing | Search programs and settings in the two-column Start menu. |
| Hover over the Sidebar clock | Open the calendar flyout. Right-click a tile to move or remove it. |
| Press **Win+E** | Browse folders in Longhorn Explorer with a Jade title bar. |
| Press **Ctrl+T**, **Ctrl+Tab** or **Ctrl+W** | Open, switch or close a folder tab. Each window supports up to six tabs with separate history. |
| Press **Win+I**, then **Ctrl+F** | Search Settings using the familiar Windows 11 categories. Some options open native Windows pages. |
| Press **Alt+Tab** or **Win+R** | Open the 4074 glass DWM thumbnail switcher (wheel & card close) or the Aurora Run dialog. |
| Middle-click taskbar / scroll on volume | Middle-click any task button to close the window; scroll the mouse wheel over the volume icon to adjust system volume. |
| Hover Sidebar Slide Show | Reveal previous / pause / next controls on the Slide Show tile; Weather and RSS auto-refresh every 30 minutes. |
| Hold **Shift** in Turn Off dialog | Classic XP/Longhorn Easter egg: switches Stand By to Hibernate, with full arrow/Tab/mnemonic keyboard navigation. |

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
