from pathlib import Path
import sys,json,struct
W=Path.cwd();A=W/'projects/rearmed-side-modules-20261127/checks';sys.path.insert(0,str(W/'work/flash-02805'));sys.path.insert(0,str(W/'projects/rearmed-clean/tools'));from live_read import Reader
from sdk_hash import resource_hash as H
l=json.loads((A/'live-module.json').read_text(encoding='utf-8-sig'));r=Reader(l['pid']);g=l['base'];u32=lambda x:struct.unpack('<I',r.read(x,4))[0];wanted={H('hellforge/attachment/armscompanies/rearmed/side_modules/muster/'+side+'/'+kind):(side,kind)for side in ['left','right']for kind in ['none','flashlight','laser']};out=[]
for j in range(u32(g+0x348da98)):
 group=r.ptr(g+0x37c5b50+8*j)
 if not group:continue
 ptr=r.ptr(group);n=u32(group+8)
 if n>40960:continue
 for i in range(n):
  b=r.read(ptr+88*i,88);key=struct.unpack_from('<Q',b,32)[0]
  if key in wanted:
   item=struct.unpack_from('<I',b,8)[0];k=item*0x5bd1e995&0xffffffff;child=(((k^(k>>24))*0x5bd1e995)^(0x34d3d6e1*0x5bd1e995))&0xffffffff;out.append(dict(side=wanted[key],item=hex(item),child=hex(child),key=hex(key)))
r.close();print(json.dumps(out,indent=2));(A/'rail-catalogue-live.json').write_text(json.dumps(out,indent=2))
