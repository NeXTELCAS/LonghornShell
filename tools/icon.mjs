// Draw a faceted jade lozenge directly into a multi-resolution Windows icon.
import { writeFileSync } from 'node:fs';
const sizes = [16, 24, 32, 48, 64, 128];
const head = Buffer.alloc(6 + sizes.length * 16);
head.writeUInt16LE(1, 2);
head.writeUInt16LE(sizes.length, 4);
const chunks = [head];
let offset = head.length;
for (const [i,n] of sizes.entries()) {
  const bmp = Buffer.alloc(40 + 4*n*n + 4*Math.ceil(n/32)*n);
  bmp.writeUInt32LE(40,0);
  bmp.writeUInt32LE(n,4);
  bmp.writeUInt32LE(2*n,8);
  bmp.writeUInt16LE(1,12);
  bmp.writeUInt16LE(32,14);
  for (let y=0;y<n;y++) for (let x=0;x<n;x++) {
    let b=0,g=0,r=0,a=0;
    for (let j=0;j<4;j++) for (let k=0;k<4;k++) {
      const u = 2*(x+(j+.5)/4)/n-1, v=2*(y+(k+.5)/4)/n-1;
      const d = Math.abs(u)+Math.abs(v);
      if (d>.99) continue;
      const shine = Math.exp(-12*((u+.28)**2+(v-.42)**2));
      const t = (v>0 ? .53 : .18)+(u<0 ? .18 : 0)+.25*shine+.14*v;
      const edge = d>.88 ? 0.06 : d>.81 ? .97 : Math.abs(v-.2*u)<.025 || Math.abs(u+.23*v)<.025 ? .83 : t;
      b+=68+178*edge; g+=48+207*edge; r+=235*edge**2; a++;
    }
    const p=40+4*(n*y+x);
    if (a) bmp.set([b/a,g/a,r/a,255*a/16],p);
    else bmp[40+4*n*n+4*Math.ceil(n/32)*y+(x>>3)] |= 128>>(x%8);
  }
  const pos = 6+i*16;
  head.set([n,n,0,0,1,0,32,0],pos);
  head.writeUInt32LE(bmp.length,pos+8);
  head.writeUInt32LE(offset,pos+12);
  chunks.push(bmp); offset+=bmp.length;
}
writeFileSync(new URL('../src/LonghornShell.ico',import.meta.url),Buffer.concat(chunks));
