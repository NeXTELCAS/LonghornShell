# 导入本地素材

[English](resources.en.md) · [文档目录](README.md) · [项目首页](../README.md)

首次使用默认启用内置 **Jade**。如果已有自定义文件夹，会优先保留原来的选择。请只使用可信且有权使用的素材。

## 在管理面板切换素材

1. 双击 EXE 打开 **Longhorn 控制中心**，下方 **素材包** 显示当前素材类型与数量。
2. 点击 **Import ZIP...**，直接选本地 ZIP，无需解压。也可选择 **Link folder...** 关联本地文件夹，这种方式需要保持文件夹路径不变。
3. 查看识别数量，选 **Yes**。选择素材不会启动外壳。已启动时会立即刷新，无需重启。取消会保留原设置。
4. 点击 **Wallpaper...**，选择壁纸缩略图后单独确认。已应用的壁纸会在退出后保留。
5. 通过 **Use Jade** 切回内置包。Jade 含 1 张壁纸、2 张轮播图、1 个开始图标和 1 个菜单音效。

[Longhorn-4074-v0.1.0.zip](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/Longhorn-4074-v0.1.0.zip) 是可选的第三方素材合集，不适用 Apache-2.0 许可。

## ZIP 格式

使用未加密的标准 ZIP，采用存储或 Deflate 压缩，文件名用 UTF-8。条目不超过 512 个，压缩包大小与导入素材解压后的总大小分别不超过 128 MiB。下列目录可以放在压缩包根目录或同一个外层文件夹下。每个图标位置仅保留一个文件，ZIP 内图片按归档顺序排列。可参考 [Jade 模板](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.0/Jade-v0.1.0.zip)。

## 制作自己的素材包

```text
Jade/
  wallpapers/Tide.png
  sidebar/Dawn.png
  sidebar/Dusk.png
  icons/start.ico
  sounds/menu.wav
```

子目录都可省略。只有壁纸时可直接选择图片所在文件夹。若存在 `wallpapers` 子目录，程序优先从该目录读取壁纸。

| 位置 | 格式与限制 |
| --- | --- |
| `wallpapers` | 最多 40 张 JPG、JPEG 或 PNG，每张不超过 24 MiB |
| `sidebar` | 最多 20 张同格式图片，按文件名自然排序，建议比例 5∶3 |
| `icons` | 方形 PNG 或 ICO，每个不超过 4 MiB，同名优先 PNG。ICO 读取第一帧 |
| `sounds` | 标准 PCM WAV，单声道或双声道，8 或 16 位，每个不超过 4 MiB |

图标文件名（省略扩展名）为 `start`, `computer`, `documents`, `photos`, `music`, `games`, `contacts`, `controlpanel`, `explorer`, `settings`, `folder`, `longhorn`。例如 `computer.png` 对应开始菜单里的 Computer，`start.ico` 对应开始按钮。图标只用于外壳绘制的位置。

音效文件名（省略扩展名）为 `menu`, `nav`, `balloon`, `sidebar-open`, `sidebar-close`, `logoff`, `shutdown`。例如 `nav.wav` 用于文件夹导航。

## 存储和恢复

导入 ZIP 会在 `%LOCALAPPDATA%\LonghornShellPortable\Packs` 保存媒体副本。成功后可移动原 ZIP。切换素材时会保留旧副本，以免影响 Windows 仍在使用的壁纸。关联文件夹只记录路径。

请选择本地固定磁盘，避免网络驱动器、过长路径、链接和仅联机的云文件。每个图片目录最多扫描 2,048 项，不递归查找。图片最长边不超过 16,384 像素，总像素不超过 6,400 万。ZIP 导入失败可核对格式，或自行解压后关联目录。需要换回壁纸时，打开 Windows **设置 → 个性化 → 背景**。

[Jade 生成脚本](../tools/sample-pack.py)创建的原创素材按 [Apache-2.0](../LICENSE) 发布。
