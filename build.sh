#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p dist
for arch in x64 arm64; do
  case $arch in x64) target=x86_64-windows-gnu ;; arm64) target=aarch64-windows-gnu ;; esac
  exe="dist/LonghornShell-v0.1.1-$arch.exe"
  zig cc -target "$target" -O2 -g0 -Wall -Wno-unused-function -Wno-unused-variable -municode \
    -o "$exe" src/main.c src/LonghornShell.rc -lgdi32 -luser32 -ladvapi32 -lshell32 -lole32 -loleaut32 \
    -luuid -ldwmapi -lwinmm -lshlwapi -lcomctl32 -lcomdlg32 -lpropsys -lpowrprof -limm32 -lmpr -Wl,--subsystem,windows
  rm -f "${exe%.exe}.pdb"
  echo "Built $exe"
done
python3 tools/sample-pack.py
python3 tools/verify.py --write
