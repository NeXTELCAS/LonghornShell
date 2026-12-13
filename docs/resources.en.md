# Import local resources

[简体中文](resources.md) · [All guides](README.en.md) · [Project](../README.en.md)

Since v0.1.1 you can link a folder of trusted media that you have permission to use. Import works offline. The shell remembers the folder path and leaves your files in place.

## Try the Jade sample

1. [Download the sample ZIP](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/Jade-Sample-v0.1.1.zip), [verify its hash](../README.en.md) and choose **Extract All** in Windows.
2. Open **Start → Longhorn Control → Import Longhorn Resources**. Select **Jade**, the folder containing the four subfolders. You can also search Settings for `Import`.
3. Expect one wallpaper, two Sidebar images, one icon and one sound. Select **Yes** to link the folder or **No** to keep your preferences.
4. Preview thumbnails under **Win+I → Personalization → Imported wallpapers**. Selecting a picture and confirming changes your Windows background. This step is optional.
5. Close all Longhorn folder and Settings windows, exit the shell and launch the EXE again. Look for a teal star on Start and two new slides in the Sidebar. Menu audio depends on your sound settings and device.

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

## Troubleshooting and reset

- Use a regular folder on a local fixed disk. Avoid ZIP files, network shares, links, online-only files and long paths. Each picture folder is scanned up to 2,048 entries without recursion. Images are limited to 16,384 pixels per side and 64 megapixels. Extreme aspect ratios may not preview.
- If you move the pack, import it again. A failed import keeps the previous selection. Missing icons and sounds fall back to built-in or system resources.
- Choose **Longhorn Control → Use defaults**, confirm, close all Longhorn windows and restart the shell. Your files stay in place. A wallpaper you applied persists in Windows. Change it in **Settings → Personalization → Background**.

The [sample generator](../tools/sample-pack.py) produces original media under [Apache-2.0](../LICENSE). Leave restricted third-party media out of public reports.
