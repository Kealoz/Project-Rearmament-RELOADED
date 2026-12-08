from pathlib import Path
import json,struct,re,sys,copy,collections
W=Path.cwd();P=W/'projects/rearmed-rifle-side-rollout-20261129';plan=json.loads((P/'host-plan.json').read_text())
s=(W/'work/rail-modules-20261127/probe.py').read_text();exec(compile(s[:s.index("m=model('muster'")],'helpers','exec'))
P=W/'projects/rearmed-rifle-side-rollout-20261129'
sys.path.insert(0,str(W/'projects/rearmed-clean/tools'));from sdk_hash import resource_hash as H
indexes={}
for pack in plan['sources']:
 index={}
 for f in sorted((P/pack/'build/stage/data').glob('*.patch_*'),key=lambda f:int(f.name.split('.patch_')[1])if re.fullmatch(r'[0-9a-f]{16}\.patch_\d+',f.name)else -1):
  if not re.fullmatch(r'[0-9a-f]{16}\.patch_\d+',f.name):continue
  with f.open('rb')as q:
   head=q.read(72);nt,n=struct.unpack_from('<II',head,4);q.seek(72+32*nt)
   for i in range(n):row=struct.unpack('<7Q6I',q.read(80));index[row[1],row[0]]=f,row
 indexes[pack]=index

def chunk(p,at,n):
 if not n:return b''
 with p.open('rb')as f:f.seek(at);b=f.read(n)
 assert len(b)==n;return b
for h in plan['hosts']:
 f,r=indexes[h['pack']][H('unit'),int(h['unit'],16)]
 cpu=chunk(f,r[2],r[7]);gpu=chunk(Path(str(f)+'.gpu_resources'),r[4],r[9]);stream=chunk(Path(str(f)+'.stream'),r[3],r[8]);m=unit.StingrayMeshFile();m.NameHash=int(h['unit'],16);m.LoadMaterialSlotNames=False
 with contextlib.redirect_stdout(io.StringIO()):m.Serialize(unit.MemoryStream(cpu),unit.MemoryStream(gpu),manager)
 out=P/'checks'/h['slug'];out.mkdir(exist_ok=True)
 for ext,bb in [('unit',cpu),('gpu',gpu),('stream',stream)]: (out/('original.'+ext)).write_bytes(bb)
 h['archive']=f.name;h['node_count']=len(m.TransformInfo.NameHashes)
 h['node_probe']=[dict(name=name,index=i,parent=m.TransformInfo.TransformEntries[i].ParentBone,pos=list(m.TransformInfo.TransformMatrices[i].ToBlenderMatrix().translation))for i,k in enumerate(m.TransformInfo.NameHashes)for name in ['boss','root','body','weapon','barrel','attach_underbarrel','attach_optic','IK_left','attach_flashlight','attach_laser']if k==unit.murmur32_hash(name.encode())]
 h['rail_components']=[]
 if not h['style'] and h['slug']!='muster':
  for mi,mesh in enumerate(m.RawMeshes):
   if mesh.LodIndex!=0 or not mesh.Indices:continue
   ps=[mesh.DEV_Transform@Vector(p)for p in mesh.VertexPositions];parent=list(range(len(ps)));canonical={}
   def root(i):
    while parent[i]!=i:parent[i]=parent[parent[i]];i=parent[i]
    return i
   def join(a,b):parent[root(a)]=root(b)
   for i,p in enumerate(ps):
    k=tuple(round(float(v),6)for v in p)
    if k in canonical:join(i,canonical[k])
    else:canonical[k]=i
   for face in mesh.Indices:join(face[0],face[1]);join(face[0],face[2])
   groups=collections.defaultdict(list)
   for i in range(len(ps)):groups[root(i)].append(i)
   for ids in groups.values():
    if len(ids)<12:continue
    lo=[min(ps[v][i]for v in ids)for i in range(3)];hi=[max(ps[v][i]for v in ids)for i in range(3)]
    if lo[1]>.15 and hi[1]-lo[1]>.035 and hi[0]-lo[0]<.08 and hi[2]-lo[2]<.09:h['rail_components'].append(dict(vertices=len(ids),bounds=[lo,hi],mesh=mi))
 print(h['name'],h['node_probe'],h['rail_components'],flush=True)
(P/'host-plan.json').write_text(json.dumps(plan,indent=2))
