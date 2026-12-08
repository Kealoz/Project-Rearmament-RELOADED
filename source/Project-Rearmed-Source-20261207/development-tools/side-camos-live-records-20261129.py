from pathlib import Path
import sys,json,struct
sys.path.insert(0,'work/flash-02805');from live_read import Reader
P=Path('projects/rearmed-side-camos-20261129/checks');info=json.loads((P/'live-modules.json').read_text(encoding='utf-8-sig'));g=next(x['Base']for x in info if x['Name']=='game.dll');r=Reader(3040);w=r.ptr(g+0x346bf98);t=r.ptr(w+0xf12478+8*88);n=3382;raw=r.read(t,16*n);out=[]
for key in [0x098d37dfa9b3f957,0x1edb27a44ac2de20,0x762a710b5e6136af,0xcaeb2bed8fdb2744]:
 hits=[struct.unpack_from('<I',raw,16*i+8)[0]for i in range(n)if struct.unpack_from('<Q',raw,16*i)[0]==key]
 for ix in hits:
  rec=r.read(t+16*n+136*ix,136);out.append(dict(key=f'{key:016x}',index=ix,unit=f'{struct.unpack_from("<Q",rec)[0]:016x}',hex=rec.hex()))
r.close();(P/'live-unit-records.json').write_text(json.dumps(out,indent=2));print(json.dumps(out,indent=2))
