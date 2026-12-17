"""Collect both standalone EXEs and current theme archives in a clean output folder."""
import argparse
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('original', type=Path, help='local copy of the current optional 4074 ZIP')
parser.add_argument('output', type=Path, help='new release directory')
args = parser.parse_args()
header = (root/'src/theme_download.h').read_text()
expected = re.search(r'#define ORIGINAL_ZIP L"([^"]+)"', header)[1]
if args.original.name != expected:
    parser.error('expected ' + expected)
for tool, params in [('verify.py', []), ('audit.py', [args.original])]:
    subprocess.run([sys.executable, root/'tools'/tool, *params], check=True)
dist = root/'dist'
checksums = (dist/'SHA256SUMS.txt').read_text().splitlines()
args.output.mkdir(parents=True, exist_ok=False)
manifest = []
for line in checksums:
    if line.startswith('#'):
        manifest.append(line)
        continue
    _, name = line.split('  ', 1)
    if name != expected:
        shutil.copyfile(dist/name, args.output/name)
        manifest.append(line)
shutil.copyfile(args.original, args.output/expected)
digest = hashlib.sha256((args.output/expected).read_bytes()).hexdigest()
manifest.append(f'{digest}  {expected}')
(args.output/'SHA256SUMS.txt').write_text('\n'.join(manifest) + '\n')
