from pathlib import Path
import sys,json,struct,datetime
W=Path.cwd(); A=W/'projects/rearmed-side-modules-20261127/checks'
sys.path.insert(0,str(W/'work/flash-02805'))
from live_read import Reader
m=json.loads((A/'live-module.json').read_text(encoding='utf-8-sig'))
r=Reader(m['pid']); manager=r.ptr(m['base']+0x347ce60)
o=manager+0x12918+3*0x618; d=r.read(o,0x618)
children=struct.unpack_from('<30I',d,4)
out=dict(timestamp=datetime.datetime.now(datetime.timezone.utc).isoformat(),pid=m['pid'],preview_unit=struct.unpack_from('<I',d)[0],base_entity=hex(struct.unpack_from('<Q',d,128)[0]),children=list(children),left_child=children[16],right_child=children[17],config_count=struct.unpack_from('<I',d,144)[0],config_keys=[hex(k) for k in struct.unpack_from('<10Q',d,152)])
r.close(); print(json.dumps(out,indent=2)); (A/'both-sides-live-proof.json').write_text(json.dumps(out,indent=2))
with (A/'preview-read-history.jsonl').open('a') as history: history.write(json.dumps(out)+'\n')
assert out['left_child'] and out['right_child'], 'Both native side children must exist'
