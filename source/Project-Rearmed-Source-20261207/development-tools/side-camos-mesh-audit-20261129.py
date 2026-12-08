from pathlib import Path
s=Path('work/rail-modules-20261127/probe.py').read_text();exec(compile(s[:s.index("m=model('muster'")],'helpers','exec'))
sys.path.insert(0,'C:/Users/aydan/Documents/Codex/2026-11-12/project-trailblaser/work');from archive_format import read,H
P=W/'projects/rearmed-side-camos-20261129';assets=read(P/'attachments/build/stage/data/4f9d32adec64bac5.patch_0');out=[]
for key in [0x098d37dfa9b3f957,0x762a710b5e6136af]:
 m=unit.StingrayMeshFile();m.NameHash=key;m.LoadMaterialSlotNames=False
 cpu,gpu,_=assets[H('unit'),key]
 with contextlib.redirect_stdout(io.StringIO()):m.Serialize(unit.MemoryStream(cpu),unit.MemoryStream(gpu),manager)
 def plain(o):
  if isinstance(o,(str,int,float,bool))or o is None:return o
  if isinstance(o,(list,tuple)):return [plain(x)for x in o]
  if hasattr(o,'__dict__'):return {k:plain(v)for k,v in vars(o).items()if not k.startswith('DEV')}
  return str(o)
 out.append(dict(key=f'{key:016x}',boneinfo=plain(m.BoneInfoArray),meshes=plain(m.MeshInfoArray),lod=plain(getattr(m,'LodGroup',None))))
(P/'checks/mesh-audit.json').write_text(json.dumps(out,indent=2));print('MESH AUDIT saved')
