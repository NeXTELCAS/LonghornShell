# 导入本地素材

[English](resources.en.md) · [文档目录](README.md) · [项目首页](../README.md)

从 v0.1.1 起，Longhorn Shell 可以读取你指定的本地文件夹。无需联网，程序只保存文件夹路径。仅使用可信且有权使用的素材。

## 试用 Jade 示例包

1. 下载 [Jade 示例包](https://github.com/NeXTELCAS/LonghornShell/releases/download/v0.1.1/Jade-Sample-v0.1.1.zip)，按[首页](../README.md)说明核对 SHA-256。右键单击 ZIP，选择“全部解压”。
2. 选择 **Start → Longhorn Control → Import Longhorn Resources**，选中解压后包含四个子目录的 **Jade** 文件夹。也可在设置里搜索 `Import`。
3. 核对数量。示例应有 1 张壁纸、2 张侧边栏图片、1 个图标和 1 个声音。选 **Yes** 关联，选 **No** 保留原配置。
4. 到 **Win+I → Personalization → Imported wallpapers** 预览壁纸。点缩略图并确认后才会更改 Windows 桌面背景。无需更换壁纸也能使用其他素材。
5. 关闭所有 Longhorn 文件夹和设置窗口，退出外壳，再次启动 EXE。开始按钮会变成青色星芒图标，侧边栏轮播示例图片。菜单音效受声音设置和设备影响。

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

## 遇到问题或恢复默认

- 请选择本地固定磁盘上的普通文件夹。不要选择 ZIP 本身、网络共享、链接或仅联机的云文件。路径过长时，请移到较短的路径。每个图片目录最多检查 2,048 项，不递归查找。图片最长边不超过 16,384 像素，总像素不超过 6,400 万，极端宽高比可能无法预览。
- 移动素材包后请重新导入。识别不到素材时不会覆盖原配置。缺少的图标和音效沿用内置或系统资源。
- 在 **Longhorn Control → Use defaults** 中确认，关闭所有 Longhorn 窗口并重启外壳。源文件会保留。已应用的壁纸由 Windows 保存，请在 **设置 → 个性化 → 背景** 中切换回来。

示例包由[生成脚本](../tools/sample-pack.py)创建，按 [Apache-2.0](../LICENSE) 发布。请勿把无权分发的图片或声音附在公开反馈中。
