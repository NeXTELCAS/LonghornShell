#!/usr/bin/env python3
"""Build Theme-Longhorn-4074-v0.1.3.zip with authentic Longhorn 4074 slides, Jan-Dec calendar photos, and Aero cursors."""
import hashlib
import shutil
import subprocess
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PROJECT = ROOT.parent
ASSETS = PROJECT / "assets"
OLD_ZIP = PROJECT / "output" / "LonghornShell-v0.1.2" / "Theme-Longhorn-4074-v0.1.1.zip"
OUT_ZIP = ROOT / "dist" / "Theme-Longhorn-4074-v0.1.3.zip"
TMP_SLIDES = ROOT / "build" / "slides_4074"

# 15 authentic Longhorn 4074/40xx wallpapers replacing the 15 Vista sample pictures in slide06..20
SLIDE_SOURCES = [
    "lh-4074.jpg",
    "lh-aurora.jpg",
    "lh-aurora-lht.jpg",
    "lh-autumn-tree.jpg",
    "lh-avalon-leaf.jpg",
    "lh-ben-lomond.jpg",
    "lh-lake-powell.jpg",
    "lh-slot-canyon.jpg",
    "lh-stonehenge.jpg",
    "lh-winter-tree.jpg",
    "lh-woods.jpg",
    "lh-searching.jpg",
    "lh-enmeshed.jpg",
    "lh-4051.jpg",
    "lh-4093.jpg",
]

CURSOR_FILES = [
    "arrow.cur",
    "working.ani",
    "busy.ani",
    "link.cur",
    "help.cur",
    "move.cur",
    "ew.cur",
    "ns.cur",
    "nesw.cur",
    "nwse.cur",
    "pen.cur",
    "unavail.cur",
    "up.cur",
]

README_TEXT = """Longhorn 4074 Resource Pack (v0.1.3)
====================================

Contents (86 media files):
- wallpapers/ : 24 Windows Longhorn 4074 / 40xx wallpapers
- sidebar/    : 20 authentic Longhorn 4074 / 40xx Sidebar slide show pictures
- calendar/   : 12 authentic Longhorn 4074 January-December monthly calendar photos
                (month-01.png through month-12.png)
- icons/      : 12 Longhorn 4074 shell icons
- sounds/     : 5 Longhorn 4074 WAV sound effects
- cursors/    : 13 authentic Longhorn 4074 Aero mouse cursors (.cur / .ani)

For study and research only. Rights belong to Microsoft and other owners.
Redistribution permission is unverified.
"""


def make_slide(src: Path, dst: Path) -> bytes:
    dst.parent.mkdir(parents=True, exist_ok=True)
    # Try macOS sips to produce a crisp 400px-wide JPEG thumbnail (~20-40 KB)
    res = subprocess.run(
        ["/usr/bin/sips", "-Z", "400", "-s", "format", "jpeg", "-s", "formatOptions", "84", str(src), "--out", str(dst)],
        capture_output=True,
        text=True,
    )
    if res.returncode == 0 and dst.exists() and dst.stat().st_size > 1024:
        return dst.read_bytes()
    # Fallback: copy original JPEG directly
    shutil.copy2(src, dst)
    return dst.read_bytes()


def main() -> None:
    TMP_SLIDES.mkdir(parents=True, exist_ok=True)
    OUT_ZIP.parent.mkdir(parents=True, exist_ok=True)

    media: dict[str, bytes] = {}

    # 1. Keep authentic icons, sounds, wallpapers, and slide01..05 from v0.1.1 zip
    with zipfile.ZipFile(OLD_ZIP, "r") as zf:
        for name in sorted(zf.namelist()):
            if name.startswith("Longhorn-4074/icons/") or name.startswith("Longhorn-4074/sounds/") or name.startswith("Longhorn-4074/wallpapers/"):
                rel = name[len("Longhorn-4074/"):]
                media[rel] = zf.read(name)
            elif name in {f"Longhorn-4074/sidebar/slide{i:02d}.jpg" for i in range(1, 6)}:
                rel = name[len("Longhorn-4074/"):]
                media[rel] = zf.read(name)

    # 2. Generate authentic Longhorn 4074 slide06..20.jpg and update assets/sidebar/
    for idx, wp_name in enumerate(SLIDE_SOURCES, start=6):
        src = ASSETS / "wallpapers" / wp_name
        if not src.exists():
            raise FileNotFoundError(src)
        tmp_out = TMP_SLIDES / f"slide{idx:02d}.jpg"
        data = make_slide(src, tmp_out)
        # Update assets/sidebar/ so local repo assets also contain zero Vista photos
        (ASSETS / "sidebar" / f"slide{idx:02d}.jpg").write_bytes(data)
        media[f"sidebar/slide{idx:02d}.jpg"] = data

    # 3. Include authentic Longhorn 4074 Jan-Dec calendar photos
    for m in range(1, 13):
        src = ASSETS / "calendar" / f"month-{m:02d}.png"
        if not src.exists():
            raise FileNotFoundError(src)
        media[f"calendar/month-{m:02d}.png"] = src.read_bytes()

    # 4. Include authentic Longhorn 4074 Aero cursors
    for cur_name in CURSOR_FILES:
        src = ASSETS / "cursors" / cur_name
        if not src.exists():
            raise FileNotFoundError(src)
        media[f"cursors/{cur_name}"] = src.read_bytes()

    # Build SHA256SUMS.txt inside zip
    sums_lines = []
    for rel in sorted(media.keys()):
        h = hashlib.sha256(media[rel]).hexdigest()
        sums_lines.append(f"{h}  {rel}")
    sums_bytes = ("\n".join(sums_lines) + "\n").encode("utf-8")

    # Write deterministic ZIP
    with zipfile.ZipFile(OUT_ZIP, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zout:
        def add_entry(path: str, payload: bytes) -> None:
            zi = zipfile.ZipInfo(f"Longhorn-4074/{path}", date_time=(2004, 4, 25, 15, 35, 0))
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.external_attr = 0o644 << 16
            zout.writestr(zi, payload)

        add_entry("README.txt", README_TEXT.encode("utf-8"))
        add_entry("SHA256SUMS.txt", sums_bytes)
        for rel in sorted(media.keys()):
            add_entry(rel, media[rel])

    zip_bytes = OUT_ZIP.read_bytes()
    orig_sha = hashlib.sha256(zip_bytes).hexdigest()

    # Compute sorted media hash matching theme_download.h original_pack()
    digests = sorted(hashlib.sha256(b).digest() for b in media.values())
    media_sha = hashlib.sha256(b"".join(digests)).hexdigest()
    media_bytes = sum(len(b) for b in media.values())

    print(f"Wrote: {OUT_ZIP}")
    print(f"ORIGINAL_BYTES = {len(zip_bytes)}")
    print(f"MEDIA_BYTES    = {media_bytes}")
    print(f"MEDIA_COUNT    = {len(media)}")
    print(f"original_sha   = \"{orig_sha}\"")
    print(f"media_sha      = \"{media_sha}\"")
    print("Wallpapers:", [k for k in sorted(media.keys()) if k.startswith("wallpapers/")][:5])


if __name__ == "__main__":
    main()
