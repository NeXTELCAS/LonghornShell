#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p dist
python3 tools/sample-pack.py
for arch in x64 arm64; do
  case $arch in x64) target=x86_64-windows-gnu ;; arm64) target=aarch64-windows-gnu ;; esac
  mkdir -p "dist/$arch"
  zig build-obj src/zip.zig -target "$target" -O ReleaseFast -fstrip -femit-bin="dist/zip-$arch.obj" -lc
  for app in LonghornShell LonghornControl; do
    exe="dist/$arch/$app.exe"
    rc=LonghornShell; flags=""
    if [ "$app" = LonghornControl ]; then rc=control; flags=-DLH_CONTROL_APP; fi
    zig cc $flags -target "$target" -O2 -g0 -Wall -Wno-unused-function -Wno-unused-variable -municode \
      -o "$exe" src/main.c "src/$rc.rc" "dist/zip-$arch.obj" -lgdi32 -luser32 -ladvapi32 -lshell32 -lole32 -loleaut32 \
      -luuid -ldwmapi -lwinhttp -lwinmm -lshlwapi -lcomctl32 -lcomdlg32 -lpropsys -lpowrprof -limm32 -lmpr -Wl,--subsystem,windows
    rm -f "${exe%.exe}.pdb"
    echo "Built $exe"
  done
done
python3 tools/verify.py --write
