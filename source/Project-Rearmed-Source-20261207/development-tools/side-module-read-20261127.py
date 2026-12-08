from pathlib import Path
import sys,json,struct
W=Path.cwd();A=W/'projects/rearmed-side-modules-20261127/checks';sys.path.insert(0,str(W/'work/flash-02805'));from live_read import Reader
l=json.loads((A/'live-module.json').read_text(encoding='utf-8-sig'));r=Reader(l['pid']);g=l['base'];world=r.ptr(g+0x346bf98);t=r.ptr(world+0xf12478+8*271);hdr=r.read(t-32,32);print('header',hdr.hex());n=382
rows=r.read(t,16*n);hits=[struct.unpack_from('<I',rows,i*16+8)[0] for i in range(n)if struct.unpack_from('<Q',rows,i*16)[0]==0x34d3d6e1cecf1bdd];print('Muster shared',n,hits)
for ix in hits:
 b=r.read(t+n*16+ix*4872,4872);print('slots',struct.unpack_from('<10I',b,80),'modelrefs',*[hex(x)for x in struct.unpack_from('<10Q',b,120)])
r.close()

