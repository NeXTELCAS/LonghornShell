# 导入本地素材

[English](resources.en.md) · [文档目录](README.md) · [项目首页](../README.md)

> **仅供学习与研究使用。**

打开 **LonghornControl.exe**，在 **概览** 页切换语言。选择素材包不会启动 Longhorn 桌面，也不会更换 Windows 壁纸。

## 选择素材包

| 素材包 | 壁纸 | 轮播图 | 图标 | 音效 |
| --- | ---: | ---: | ---: | ---: |
| [Longhorn-4074-v0.1.1.zip](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/Longhorn-4074-v0.1.1.zip) | 24 | 20 | 12 | 5 |
| 内置 Jade（[可选模板 ZIP](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/Jade-v0.1.1.zip)） | 1 | 2 | 1 | 1 |

首次使用默认选中 Jade。已有的自定义选择会保留。Longhorn 合集含第三方素材及截图提取图标，权利归各自权利人所有，不适用项目的 Apache-2.0 许可，再分发授权尚未核实。请只导入你信任且有权使用的文件。

## 下载 4074 原版素材包

在启动提示中点击 **下载**，或在 **素材包** 页点击 **下载 Longhorn 4074**。只有点击下载才会为获取素材包连接 GitHub。程序核对内置的 SHA-256 后，把约 9.5 MiB 的 ZIP 保存到本机“下载”文件夹，不覆盖已有文件。可以取消下载，也可以下载后拒绝导入，已保存的 ZIP 可留待下次使用。

使用 v0.1.0 或 v0.1.1 的完整原版 4074 素材时不会弹窗，关联文件夹也能识别。**暂不使用** 仅跳过这一次。勾选 **不再提示** 会为当前用户永久关闭推荐。需要时在 **素材包** 页勾选“使用其他素材包时，启动控制中心会推荐 Longhorn 4074”。离线时可手动导入。

## 在控制中心导入

1. 在 **素材包** 下点击 **手动导入 ZIP...**，直接选择素材包，无需解压。若使用文件夹，请点 **关联文件夹...**，选择直接包含素材子目录的文件夹，并保留原路径。
2. 核对确认框里的数量，选择 **是**（Yes）。原版包会显示 **Longhorn 4074**，其他导入的素材包显示 **自定义**。取消则保留原设置。正在运行的 Longhorn 桌面会立即刷新，否则下次启动时生效。
3. 想更换背景时，点击 **选择壁纸...**，在 **个性化** 页点击缩略图并单独确认。退出外壳或切换素材包后，已应用的壁纸仍会保留。
4. 要恢复内置图标、轮播图和声音，点击 **使用 Jade** 并确认。要恢复之前的 Windows 壁纸，请在 **设置 → 个性化 → 背景** 中重新选择。

## ZIP 格式

使用未加密的标准 ZIP，采用存储或 Deflate 压缩，文件名用 UTF-8。条目不超过 512 个，压缩包大小与导入素材解压后的总大小分别不超过 128 MiB。下列目录可以放在压缩包根目录或同一个外层文件夹下。每个图标位置仅保留一个文件，ZIP 内图片按归档顺序排列。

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
| `sidebar` | 最多 20 张同格式图片，关联文件夹时按文件名自然排序，建议比例 5∶3 |
| `icons` | 方形 PNG 或 ICO，每个不超过 4 MiB，关联文件夹中同名优先 PNG。ICO 优先选取 64×64 的方形图层，若没有则选取最接近且不小于该尺寸的图层，否则选取最大可用方形图层 |
| `sounds` | 标准 PCM WAV，单声道或双声道，8 或 16 位，每个不超过 4 MiB |

图标文件名（省略扩展名）为 `start`, `computer`, `documents`, `photos`, `music`, `games`, `contacts`, `controlpanel`, `explorer`, `settings`, `folder`, `longhorn`。例如 `computer.png` 对应开始菜单里的 Computer，`start.ico` 对应开始按钮。内置 Jade 和原版包的开始按钮采用四色旗帜，其他自定义开始图标仍优先使用。

音效文件名（省略扩展名）为 `menu`, `nav`, `balloon`, `sidebar-open`, `sidebar-close`, `logoff`, `shutdown`。例如 `nav.wav` 用于文件夹导航。

## 存储和恢复

导入 ZIP 会在 `%LOCALAPPDATA%\LonghornShellPortable\Packs` 保存媒体副本。成功后可移动原 ZIP。切换素材时会保留旧副本，以免影响 Windows 仍在使用的壁纸。关联文件夹只记录路径。

请选择本地固定磁盘，避免网络驱动器、过长路径、链接和仅联机的云文件。每个图片目录最多扫描 2,048 项，不递归查找。图片最长边不超过 16,384 像素，总像素不超过 6,400 万。ZIP 导入失败可核对格式，或自行解压后关联目录。

[Jade 生成脚本](../tools/sample-pack.py)创建的原创素材按 [Apache-2.0](../LICENSE) 发布。
