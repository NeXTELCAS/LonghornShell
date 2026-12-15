"""Check bilingual UI coverage, guide pairs and relative links without a network."""
from pathlib import Path
import re
import json
import hashlib
import sys
import zipfile

root = Path(__file__).resolve().parents[1]
source = root/'src'
docs = root/'docs'
catalog = (source/'language.h').read_text()
pairs = re.findall(r'    \{ L"(.*?)", L"(.*?)" \},', catalog)
translations = dict(pairs)
assert len(pairs) == len(translations)
assert list(translations) == sorted(translations, key=lambda k: json.loads('"'+k+'"'))
for key, value in pairs:
    assert value and re.findall(r'%[.\d]*l?[sudf%]', key) == re.findall(r'%[.\d]*l?[sudf%]', value), key
settings = (source/'settings.c').read_text()
pages = re.findall(r'\[SP_\w+\] = \{ L".*?", L"(.*?)", L".*?", L"(.*?)" \}', settings)
labels = re.findall(r'\{ SP_\w+, SD_\w+, L"(.*?)"', settings)
assert len(pages) == 14 and len(labels) >= 150 and 'SP_LONGHORN' not in settings
keys = set(labels + [item for page in pages for item in page])
for path in source.glob('*.[ch]'):
    keys.update(re.findall(r'\btr\(L"(.*?)"\)', path.read_text()))
assert not keys - translations.keys(), sorted(keys - translations.keys())
options = re.findall(
    r'\{L"([^"]*)",L"([^"]*)",L"([^"]*)",\s*L"([^"]*)",\s*L"([^"]*)",'
    r'[01],[0123],(?:TRUE|FALSE)\}',
    (source/'control.c').read_text(),
)
assert len(options) == 37 and len({key for key, *_ in options}) == len(options)
assert all(en and help_en and re.search('[一-龥]', zh) and re.search('[一-龥]', help_zh)
           for _, en, zh, help_en, help_zh in options)
assert (root/'README.md').read_bytes() == (root/'README.zh-CN.md').read_bytes()
guides = list(docs.glob('*.md'))
for path in guides + list(root.glob('README*.md')):
    text = path.read_text()
    if path in guides:
        other = path.name.replace('.en.md','.md') if path.name.endswith('.en.md') else path.stem+'.en.md'
        assert (docs/other).is_file() and '('+other+')' in text, path
    if path.name.startswith('README'):
        assert text.splitlines()[2].startswith('> **Longhorn '), path
        assert 'study and research only' in text.splitlines()[2] or '仅供学习与研究使用' in text.splitlines()[2]
    for url in re.findall(r'\]\(([^)]+)\)', text):
        if '://' not in url:
            assert (path.parent/url.split('#')[0]).exists(), (path,url)
    if not path.name.startswith('v0.1.0'):
        for stale in ['More settings...', '更多设置', 'desktop.png', 'icon.mjs', 'ICO uses the first frame', 'ICO 读取第一帧','/download/v0.1.0/']:
            assert stale not in text, (path,stale)
print(f'{len(guides)//2} guide pairs, {len(pages)} pages, {len(labels)} entries, {len(options)} switches, {len(pairs)} translations')
for path in root.glob('README*.md'):
    readme = path.read_text()
    for image in ('jade.png', 'longhorn.png'):
        assert readme.count('(docs/'+image+')') == 1, path
    for arch in ('x64','arm64'):
        assert f'LonghornShell-v0.1.6-{arch}.exe' in readme
    assert readme.index('docs/longhorn.png') < readme.index('docs/jade.png')

# Optionally pass the original distribution ZIP. The app checks the exact archive
# on download and the order-independent media digest after import.
if len(sys.argv)>1:
    archive = Path(sys.argv[1])
    data = archive.read_bytes()
    header = (source/'theme_download.h').read_text()
    assert 'ORIGINAL_BYTES='+str(len(data))+',' in header
    assert 'original_sha[]="'+hashlib.sha256(data).hexdigest()+'"' in header
    with zipfile.ZipFile(archive) as z:
        media = [z.read(n) for n in z.namelist() if n.endswith(('.jpg','.png','.wav','.cur','.ani'))]
    digests = sorted(hashlib.sha256(file).digest() for file in media)
    assert 'MEDIA_COUNT='+str(len(media))+' ' in header
    assert 'MEDIA_BYTES='+str(sum(map(len,media)))+',' in header
    assert 'media_sha[]="'+hashlib.sha256(b''.join(digests)).hexdigest()+'"' in header
    print(f'Archive and {len(media)} media files match the controller')
