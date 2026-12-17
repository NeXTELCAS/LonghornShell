# Import local resources

[简体中文](resources.md) · [All guides](README.en.md) · [Themes repo](https://github.com/NeXTELCAS/LonghornShell-Themes) · [Project](../README.en.md)

> **For study and research only.**

Open **Longhorn Shell**. Switch languages in **Overview**. Selecting a pack leaves the Windows desktop and wallpaper in place.

## Choose a pack

| Pack | Wallpapers | Slides | Monthly calendar images | Icons | Sounds | Cursors |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [Theme-Longhorn-4074-v0.1.3.zip](https://github.com/NeXTELCAS/LonghornShell-Themes/releases/download/longhorn-4074-v0.1.3/Theme-Longhorn-4074-v0.1.3.zip) | 24 | 20 | 12 | 12 | 5 | 13 |
| Built-in Jade ([optional template ZIP](https://github.com/NeXTELCAS/LonghornShell-Themes/releases/download/jade-v0.1.1/Theme-Jade-v0.1.1.zip)) | 1 | 2 | — | 1 | 1 | — |

Jade is the default on a fresh profile. Existing selections are preserved. The Longhorn collection includes third-party media and icons extracted from screenshots. Their owners retain their rights. Apache-2.0 excludes this collection, and redistribution permission has not been verified. Only import trusted files you have permission to use.

## Download the original 4074 pack

Choose **Download** in the prompt or on the Resources page. The app downloads the 10.8 MiB archive from the dedicated [LonghornShell-Themes](https://github.com/NeXTELCAS/LonghornShell-Themes) repository and checks it against its embedded SHA-256. Declining import keeps the verified ZIP.

In **Themes & packs**, use **Copy 4074 download link** to copy the direct URL, or **Download Jade ZIP** to save a verified template from the themes repository. Use **Open Themes** to find the ZIP.

**Resources → Theme manager** keeps up to 64 imported or linked themes. Select one and choose **Switch**, or choose **Use Jade**. Forgetting an inactive theme keeps its files. Downloads and imported media are stored in `%LOCALAPPDATA%\LonghornShell\Themes`. The app checks saved 4074 media or the cached ZIP before downloading. If you have an older ZIP in Downloads, import it once.

**Pack versions change only when their content changes, and packs are hosted separately from the app.** Official and third-party community theme packs are maintained in [LonghornShell-Themes](https://github.com/NeXTELCAS/LonghornShell-Themes) (contributions from third-party creators are welcome). The Longhorn 4074 pack is now v0.1.3 (with 13 authentic Aero cursors). The Jade template remains at v0.1.1.

The prompt skips verified v0.1.3 media, including linked folders. **Not now** skips one launch. **Do not show again** disables the prompt for this Windows user. Re-enable **Recommend Longhorn 4074 on startup when another pack is active** under **Resources**. Manual import works offline.

## Import a pack in Longhorn Control

1. Under **Resources**, select **Import ZIP...** and open the ZIP directly. For a folder, select **Link folder...** and choose the folder containing the media subfolders. Keep it at the original path.
2. Check the counts and choose **Yes**. The panel shows **Longhorn 4074** for the original pack and **Custom** for other imports. Cancel to keep the previous pack. A running Longhorn desktop refreshes immediately. Otherwise, the change takes effect next time you start it.
3. To change your background, select **Choose wallpaper...**, click a thumbnail in **Personalization** and confirm separately. The wallpaper persists after you exit or switch packs.
4. Select **Use Jade** and confirm to restore the built-in icons, slides and sounds. To restore your previous wallpaper, select it again in Windows **Settings → Personalization → Background**.

## ZIP requirements

Use a standard unencrypted ZIP (stored or Deflate, UTF-8 names) with up to 512 entries. Both the archive and total imported data must fit within 128 MiB. Place the following folders at the archive root or under a single pack folder. Use one file per icon slot. ZIP pictures follow archive order.

## Create a pack

```text
Jade/
  wallpapers/Tide.png
  sidebar/Dawn.png
  sidebar/Dusk.png
  calendar/month-01.png
  icons/start.ico
  sounds/menu.wav
  cursors/arrow.cur
```

All subfolders are optional. To import just wallpapers, choose a folder of pictures. A `wallpapers` subfolder takes priority over pictures in the root.

| Location | Formats and limits |
| --- | --- |
| `wallpapers` | Up to 40 JPG, JPEG or PNG files, up to 24 MiB each |
| `sidebar` | Up to 20 pictures with the same limits. Linked folders use natural filename order. Recommended aspect ratio 5∶3 |
| `calendar` | Use `month-01.png` through `month-12.png`. JPG also works. The filename determines the month |
| `icons` | Square PNG or ICO up to 4 MiB. Linked folders prioritize PNG. ICO prefers a 64×64 square frame, then the smallest larger square frame, then the largest smaller one |
| `sounds` | Standard PCM WAV, mono or stereo, 8 or 16 bit, up to 4 MiB |
| `cursors` | Standard Windows `.cur` or animated `.ani` files (up to 13 Aero slots such as `arrow`, `busy`, `wait`); original cursors are backed up and restored automatically |

Supported icon names without extensions are `start`, `computer`, `documents`, `photos`, `music`, `games`, `contacts`, `controlpanel`, `explorer`, `settings`, `folder`, `longhorn`. For example, `computer.png` appears beside Computer in Start and `start.ico` on the Start button. Only shell-drawn icons are affected.

The built-in Jade and original Longhorn pack use a four-color Start flag. Custom Start images still take priority.

Supported sound names without extensions are `menu`, `nav`, `balloon`, `sidebar-open`, `sidebar-close`, `logoff`, `shutdown`. Use `nav.wav` for folder navigation.

## Storage and recovery

ZIP imports keep local media copies under `%LOCALAPPDATA%\LonghornShell\Themes`. You can move the original ZIP after import. Switching packs leaves prior copies in place, including wallpapers Windows may still use. Folder links only store the source path.

Use a local fixed disk and short paths. Avoid network drives, links and online-only files. The folder scanner checks at most 2,048 entries per picture directory without recursion. Images are limited to 16,384 pixels per side and 64 megapixels. If a ZIP fails, check file types or extract it yourself and link its folder.

The [Jade generator](../tools/sample-pack.py) creates original media under [Apache-2.0](../LICENSE).
