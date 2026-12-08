from pathlib import Path
import sys,json,struct
W=Path.cwd();A=W/'projects/rearmed-side-modules-20261127/checks';sys.path.insert(0,str(W/'work/flash-02805'));from live_read import Reader
l=json.loads((A/'live-module.json').read_text(encoding='utf-8-sig'));r=Reader(l['pid']);out=[]
for w in [0x190f6223c40,0x18e2f2c9190]:
 b=r.read(w+0x7c0,0x200);o=dict(widget=hex(w),visible=b[1],lane=struct.unpack_from('<I',b,0x30)[0],descriptor=hex(struct.unpack_from('<Q',b,0x38)[0]),configs=[])
 for off in [0x908,0x960]:
  c=r.read(w+off,88);o['configs'].append(dict(offset=hex(off),count=struct.unpack_from('<I',c)[0],keys=[hex(k)for k in struct.unpack_from('<10Q',c,8)]))
 out.append(o)
r.close();print(json.dumps(out,indent=2));(A/'preview-capture.json').write_text(json.dumps(out,indent=2))
