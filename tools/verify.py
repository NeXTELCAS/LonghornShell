"""Check both portable binaries, then compare (or generate) SHA256SUMS.txt."""
import argparse
import hashlib
from pathlib import Path
import struct
import zipfile

DIST = Path(__file__).resolve().parent.parent / 'dist'


def check(arch, machine, app):
    path = DIST / arch / (app+'.exe')
    data = path.read_bytes()
    pe = struct.unpack_from('<I', data, 60)[0]
    if data[:2] != b'MZ' or data[pe:pe+4] != b'PE\0\0':
        raise ValueError(f'Invalid PE file: {path}')
    if struct.unpack_from('<H', data, pe+4)[0] != machine or struct.unpack_from('<H', data, pe+92)[0] != 2:
        raise ValueError(f'Unexpected CPU or subsystem: {path}')
    vi = data.index(struct.pack('<I', 0xfeef04bd))
    if struct.unpack_from('<4I', data, vi+8) != (1, 65536+4074)*2:
        raise ValueError(f'Unexpected numeric version in {path}')
    fields = ['0.1.1.4074', '0.1.1', 'NeXTELCAS', 'ResourceFolder', app+'.exe', '/start']
    fields += (['SettingsGlass', 'Exit Longhorn Shell', 'Find a setting', '查找设置', 'LonghornControl.exe']
               if app == 'LonghornShell' else
               ['Import ZIP...', 'Use Jade', 'Link folder...', 'Start Longhorn', 'Restore Windows', '启动 Longhorn'])
    for field in fields:
        if (field+'\0').encode('utf-16le') not in data:
            raise ValueError(f'Missing field {field}')
    if b'level="asInvoker"' not in data:
        raise ValueError('Expected a non-elevating manifest')
    for value in ['LH4074PK', '3.3.0.4074', 'ApplyUser.ps1', 'UpdateGuard.ps1',
                  'powershell.exe', '/Users/', 'Desktop/']:
        if any(value.encode(enc) in data for enc in ('utf-8','utf-16le')):
            raise ValueError(f'Unexpected content in {path.name}: {value}')
    return path


def bundle(arch, machine, write):
    files = [check(arch, machine, app) for app in ('LonghornShell', 'LonghornControl')]
    files += [DIST.parent/'LICENSE']
    archive = DIST / f'LonghornShell-v0.1.1-{arch}.zip'
    if write:
        with zipfile.ZipFile(archive, 'w', compression=zipfile.ZIP_DEFLATED) as out:
            for path in files:
                out.write(path, path.name)
    with zipfile.ZipFile(archive) as z:
        if z.namelist() != [p.name for p in files] or any(z.read(p.name) != p.read_bytes() for p in files):
            raise ValueError(f'Invalid application archive: {archive}')
    return f'{hashlib.sha256(archive.read_bytes()).hexdigest()}  {archive.name}\n'


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--write', action='store_true', help='generate checksums after a build')
    args = parser.parse_args()
    sums = bundle('x64', 0x8664, args.write) + bundle('arm64', 0xaa64, args.write)
    sample = DIST / 'Jade-v0.1.1.zip'
    sums += f'{hashlib.sha256(sample.read_bytes()).hexdigest()}  {sample.name}\n'
    output = DIST / 'SHA256SUMS.txt'
    if args.write:
        output.write_text(sums)
    if output.read_text() != sums:
        raise SystemExit('Checksum mismatch')
    print(sums, end='')
