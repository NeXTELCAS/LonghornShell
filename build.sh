#!/bin/sh
set -eu
VERSION=0.1.5a
cd "$(dirname "$0")"
mkdir -p dist
python3 tools/sample-pack.py
for arch in x64 arm64; do
  case $arch in x64) target=x86_64-windows-gnu ;; arm64) target=aarch64-windows-gnu ;; esac
  mkdir -p "dist/$arch"
  zig build-obj src/zip.zig -target "$target" -O ReleaseFast -fstrip -femit-bin="dist/zip-$arch.obj" -lc
  exe="dist/LonghornShell-v$VERSION-$arch.exe"
  rc=LonghornShell
  zig cc -target "$target" -O2 -g0 -Wall -Wno-unused-function -Wno-unused-variable -municode \
    -o "$exe" src/main.c "src/$rc.rc" "dist/zip-$arch.obj" -lgdi32 -luser32 -ladvapi32 -lshell32 -lole32 -loleaut32 \
    -luuid -ldwmapi -lwinhttp -lwinmm -lshlwapi -lcomctl32 -lcomdlg32 -lpropsys -lpowrprof -limm32 -lmpr -Wl,--subsystem,windows
  rm -f "${exe%.exe}.pdb"
  echo "Built $exe"

  cpdll="dist/LonghornCredProvider-$arch.dll"
  zig cc -target "$target" -O2 -g0 -shared -Wall -Wno-unused-function -Wno-unused-variable \
    -o "$cpdll" experimental/cred_provider.c -lole32 -lgdi32 -ladvapi32 -lsecur32 -luuid
  rm -f "${cpdll%.dll}.pdb" "${cpdll%.dll}.lib"
  echo "Built $cpdll"

  lui="dist/LonghornLogonUI-$arch.exe"
  zig cc -target "$target" -O2 -g0 -Wall -Wno-unused-function -Wno-unused-variable -municode \
    -o "$lui" experimental/logonui.c -lgdi32 -luser32 -ladvapi32 -lole32 -lwindowscodecs -lshlwapi -Wl,--subsystem,windows
  rm -f "${lui%.exe}.pdb"
  echo "Built $lui"
done
python3 tools/verify.py --write
