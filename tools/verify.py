"""Check both portable binaries, then compare (or generate) SHA256SUMS.txt."""
import argparse
import hashlib
from pathlib import Path
import re
import struct


DIST = Path(__file__).resolve().parent.parent / 'dist'
VERSION = '0.1.9'
BUILD_REVISION = re.search(r'^#define BUILD_REVISION (\d+)u$', (DIST.parent/'src/update.h').read_text(), re.M)[1]


def check(arch, machine, app):
    path = DIST / f'{app}-v{VERSION}-{arch}.exe'
    data = path.read_bytes()
    pe = struct.unpack_from('<I', data, 60)[0]
    if data[:2] != b'MZ' or data[pe:pe+4] != b'PE\0\0':
        raise ValueError(f'Invalid PE file: {path}')
    if struct.unpack_from('<H', data, pe+4)[0] != machine or struct.unpack_from('<H', data, pe+92)[0] != 2:
        raise ValueError(f'Unexpected CPU or subsystem: {path}')
    vi = data.index(struct.pack('<I', 0xfeef04bd))
    if struct.unpack_from('<4I', data, vi+8) != (1, (9 << 16) + 4074)*2:
        raise ValueError(f'Unexpected numeric version in {path}')
    fields = ['0.1.9.4074', '0.1.9', 'NeXTELCAS', 'ResourceFolder', app+'.exe', '/start']
    fields += ['SettingsGlass', 'Exit Longhorn Shell', 'Find a setting', '查找设置', 'Apache-2.0.md',
               'Import ZIP...', 'Use Jade', 'Link folder...', 'Start Longhorn', 'Restore Windows', '启动 Longhorn', 'TaskGrouping', 'KeepPins', 'AutoUpdate', 'ThemePath%d',
               '/NeXTELCAS/LonghornShell/releases/download/v%ls/%ls', '/oldexe=', '/apply-update',
               'Archive Versions', 'https://github.com/NeXTELCAS/LonghornShell',
               'https://github.com/NeXTELCAS/LonghornShell-Themes',
               'https://github.com/NeXTELCAS/LonghornShell-Themes/releases/download/longhorn-4074-v0.1.3/Theme-Longhorn-4074-v0.1.3.zip',
               '/NeXTELCAS/LonghornShell-Themes/releases/download/jade-v0.1.1/Theme-Jade-v0.1.1.zip']
    for field in fields:
        if (field+'\0').encode('utf-16le') not in data:
            raise ValueError(f'Missing field {field}')
    if b'level="asInvoker"' not in data:
        raise ValueError('Expected a non-elevating manifest')
    for value in ['LonghornControl.exe', 'LH4074PK', '3.3.0.4074', 'ApplyUser.ps1', 'UpdateGuard.ps1',
                  'powershell.exe', '/Users/', 'Desktop/']:
        if any(value.encode(enc) in data for enc in ('utf-8','utf-16le')):
            raise ValueError(f'Unexpected content in {path.name}: {value}')
    return path


def executable_hash(arch, machine):
    archive = check(arch, machine, 'LonghornShell')
    if (DIST.parent/'LICENSE').read_bytes() not in archive.read_bytes():
        raise ValueError('Missing license')
    return f'{hashlib.sha256(archive.read_bytes()).hexdigest()}  {archive.name}\n'


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--write', action='store_true', help='generate checksums after a build')
    args = parser.parse_args()
    sums = f'# LonghornShell {VERSION}\n# Build revision {BUILD_REVISION}\n' + executable_hash('x64', 0x8664) + executable_hash('arm64', 0xaa64)
    for extra in ('LonghornLogonUI-x64.exe', 'LonghornLogonUI-arm64.exe', 'LonghornCredProvider-x64.dll', 'LonghornCredProvider-arm64.dll'):
        p = DIST / extra
        if p.exists():
            sums += f'{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n'
    output = DIST / 'SHA256SUMS.txt'
    if args.write:
        output.write_text(sums)
    if output.read_text() != sums:
        raise SystemExit('Checksum mismatch')
    print(sums, end='')
