"""Generate an original, reproducible Jade sample pack with Python 3."""
from pathlib import Path
import io
import math
import struct
import wave
import zipfile
import zlib
import hashlib

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / 'dist' / 'Jade-v0.1.0.zip'


def chunk(tag, data):
    return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data))


def ribbons(w, h, phase):
    """Flowing translucent ridges over a blue-green sky."""
    rows = bytearray()
    curves = []
    for x in range(w):
        u = x/w
        heights = [0.50 + 0.13*i + 0.21*math.sin(5*u + phase + i*.51)
                   - .115*math.cos(2.9*u + phase) for i in range(3)]
        curves.append((u, heights))
    for y in range(h):
        rows.append(0)
        v = y/h
        for u, (a,b,c) in curves:
            light = 1/(1 + 8*((u-.71)**2 + (v-.48)**2))
            glow = .9/(1+42*abs(v-a)) + .7/(1+60*abs(v-b)) + .6/(1+63*abs(v-c))
            sea = .24*(v>a) + .32*(v>b) + .23*(v>c)
            g = 36 + 123*light + 52*v + 118*glow - 137*sea
            r = 5 + 46*light + 151*glow + 26*sea
            blue = 76 + 122*light + 36*v + 86*glow - 126*sea
            rows.extend((min(255,int(r)),max(0,min(255,int(g))),min(255,int(blue))))
    header = struct.pack('>IIBBBBB', w,h,8,2,0,0,0)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR',header) +
            chunk(b'IDAT',zlib.compress(rows,7)) + chunk(b'IEND',b''))


def orb():
    # Single-frame ICO containing a transparent 64px PNG.
    rows=bytearray()
    for y in range(64):
        rows.append(0)
        for x in range(64):
            u,v=(x-31.5)/31,(y-31.5)/31
            r=math.hypot(u,v)
            gloss=math.exp(-6*((u+.24)**2+(v+.55)**2))
            shine=math.sqrt(abs(u)) + math.sqrt(abs(v)) < .83
            a=max(0,min(255,int((1-r)*7905)))
            rgb=(255,255,244) if shine else (int(8+175*gloss),int(145+82*gloss-24*v),int(165+72*gloss+25*v))
            rows.extend((*rgb,a))
    header=struct.pack('>IIBBBBB',64,64,8,6,0,0,0)
    png=(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR',header) +
         chunk(b'IDAT',zlib.compress(rows)) + chunk(b'IEND',b''))
    return struct.pack('<HHHBBBBHHII',0,1,1,64,64,0,0,1,32,len(png),22)+png


def chime():
    out = io.BytesIO()
    with wave.open(out,'wb') as wav:
        wav.setparams((1,2,22050,0,'NONE',''))
        for n in range(3969):
            t = n/22050
            env = min(1,t*160)*math.exp(-30*t)
            tone = sum(math.sin(2*math.pi*f*t) for f in (660,990))
            wav.writeframesraw(struct.pack('<h',int(2400*env*tone)))
    return out.getvalue()


if __name__ == '__main__':
    OUT.parent.mkdir(exist_ok=True)
    with zipfile.ZipFile(OUT,'w') as z:
        def add(name, content):
            z.writestr(zipfile.ZipInfo('Jade/'+name),content,zipfile.ZIP_DEFLATED)
        add('LICENSE.txt',(ROOT/'LICENSE').read_bytes())
        add('README.txt','Jade / NeXTELCAS 2026 / Apache-2.0\r\nJade is built in. Select Import ZIP in Longhorn Control to load a pack.\r\nJade 已内置。可用 Longhorn Control 的 Import ZIP 直接导入素材包。\r\n')
        add('wallpapers/Tide.png',ribbons(1920,1080,0))
        add('sidebar/Dawn.png',ribbons(640,384,1.4))
        add('sidebar/Dusk.png',ribbons(640,384,3.5))
        add('icons/start.ico',orb())
        add('sounds/menu.wav',chime())
    print(hashlib.sha256(OUT.read_bytes()).hexdigest(), OUT.name)
