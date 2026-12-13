# Import local resources

[简体中文](resources.md) · [All guides](README.en.md) · [Project](../README.en.md)

**Jade** is active by default on a fresh profile. Existing linked folders take priority. Use trusted media that you have permission to use.

## Switch packs in Longhorn Control

1. Double-click the EXE to open **Longhorn Control**. The **Resource packs** section shows the active selection and media counts.
2. Choose **Import ZIP...** and select a local archive directly. **Link folder...** reads files in place instead. Keep a linked folder at its original path.
3. Check the counts and choose **Yes**. Importing a pack leaves Windows in place. A running Longhorn shell refreshes immediately. Cancel to keep the previous pack.
4. Select **Wallpaper...** and click a thumbnail to set a Windows background. This requires separate confirmation and persists when the shell exits.
5. Select **Use Jade** to restore the bundled pack. It includes a wallpaper, two slides, a Start icon and a menu sound.

[Longhorn-4074-v0.1.0.zip](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/Longhorn-4074-v0.1.0.zip) is an optional third-party collection outside the Apache-2.0 license.

## ZIP requirements

Use a standard unencrypted ZIP (stored or Deflate, UTF-8 names) with up to 512 entries. Both the archive and total imported data must fit within 128 MiB. Place the following folders at the archive root or under a single pack folder. Use one file per icon slot. ZIP pictures follow archive order. The optional [Jade template](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/Jade-v0.1.0.zip) shows the layout.

## Create a pack

```text
Jade/
  wallpapers/Tide.png
  sidebar/Dawn.png
  sidebar/Dusk.png
  icons/start.ico
  sounds/menu.wav
```

All subfolders are optional. To import just wallpapers, choose a folder of pictures. A `wallpapers` subfolder takes priority over pictures in the root.

| Location | Formats and limits |
| --- | --- |
| `wallpapers` | Up to 40 JPG, JPEG or PNG files, up to 24 MiB each |
| `sidebar` | Up to 20 pictures with the same limits, in natural filename order. Recommended aspect ratio 5∶3 |
| `icons` | Square PNG or ICO up to 4 MiB. PNG takes priority. ICO uses the first frame |
| `sounds` | Standard PCM WAV, mono or stereo, 8 or 16 bit, up to 4 MiB |

Supported icon names without extensions are `start`, `computer`, `documents`, `photos`, `music`, `games`, `contacts`, `controlpanel`, `explorer`, `settings`, `folder`, `longhorn`. For example, `computer.png` appears beside Computer in Start and `start.ico` on the Start button. Only shell-drawn icons are affected.

Supported sound names without extensions are `menu`, `nav`, `balloon`, `sidebar-open`, `sidebar-close`, `logoff`, `shutdown`. Use `nav.wav` for folder navigation.

## Storage and recovery

ZIP imports keep local media copies under `%LOCALAPPDATA%\LonghornShellPortable\Packs`. You can move the original ZIP after import. Switching packs leaves prior copies in place, including wallpapers Windows may still use. Folder links only store the source path.

Use a local fixed disk and short paths. Avoid network drives, links and online-only files. The folder scanner checks at most 2,048 entries per picture directory without recursion. Images are limited to 16,384 pixels per side and 64 megapixels. If a ZIP fails, check file types or extract it yourself and link its folder. To change your wallpaper, open Windows **Settings → Personalization → Background**.

The [Jade generator](../tools/sample-pack.py) creates original media under [Apache-2.0](../LICENSE).
