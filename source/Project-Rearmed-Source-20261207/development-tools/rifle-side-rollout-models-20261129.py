from pathlib import Path
import json,copy,struct,sys,math,hashlib
W=Path.cwd();P=W/'projects/rearmed-rifle-side-rollout-20261129';plan=json.loads((P/'host-plan.json').read_text())
s=(W/'work/rail-modules-20261127/probe.py').read_text();exec(compile(s[:s.index("m=model('muster'")],'helpers','exec'))
P=W/'projects/rearmed-rifle-side-rollout-20261129'
from mathutils.bvhtree import BVHTree
sys.path.insert(0,'C:/Users/aydan/Documents/Codex/2026-11-12/project-trailblaser/work');from archive_format import read as ar_read,write as ar_write,H
overrides={};proof=[]
centers={'ar52_reclaimer':(.355,.068),'fal_battle_rifle':(.405,.102),'sar50_whisperer':(.455,.132),'br36_inflictor':(.435,.132),'hellhound':(.425,.108),'ar25gl_obliterator':(.435,.133),'sar38_oppressor':(.405,.126),'ar24_custodian':(.335,.105),'br70_mandate':(.35,.107),'br36c_inflictor':(.415,.132),'br62h':(.36,.105),'jar5c':(.415,.112),'carbine':(.305,.09),'quorum':(.385,.104),'liberator':(.25,.12),'tenderizer':(.32,.1),'ar23l_legacy':(.285,.097),'ar23lgl_legacy':(.285,.12),'detainment':(.43,.143),'redline':(.32,.065),'shredder':(.41,.103),'executioner':(.42,.133)}

def parse(cpu,gpu,key):
 m=unit.StingrayMeshFile();m.NameHash=key;m.LoadMaterialSlotNames=False
 with contextlib.redirect_stdout(io.StringIO()):m.Serialize(unit.MemoryStream(cpu),unit.MemoryStream(gpu),manager)
 return m
def draw(m,world,label,color):
 lod=0 if any(x.LodIndex==0 and x.Indices for x in m.RawMeshes)else min(x.LodIndex for x in m.RawMeshes if x.Indices)
 for mesh in m.RawMeshes:
  if mesh.LodIndex!=lod or not mesh.Indices or mesh.IsCullingBody():continue
  ids=sorted({i for f in mesh.Indices for i in f});mapping={v:i for i,v in enumerate(ids)}
  geo=bpy.data.meshes.new(label);geo.from_pydata([world@mesh.DEV_Transform@Vector(mesh.VertexPositions[i])for i in ids],[],[[mapping[i]for i in f]for f in mesh.Indices]);ob=bpy.data.objects.new(label,geo);bpy.context.scene.collection.objects.link(ob);ob.color=color

# The original plain-style identities stay stable for the accepted Muster save.
# Rail-backed visuals have separate new identities so no style overrides another.
ap=P/'attachments/build/stage/data/4f9d32adec64bac5.patch_0';assets=ar_read(ap);library=W/'outputs/Reusable-Muster-Rail-Modules/native';modules={}
for label,oldkey in [('flashlight',0x098d37dfa9b3f957),('laser',0x1edb27a44ac2de20)]:
 modules[0,label]=parse(*assets[H('unit'),oldkey][:2],oldkey)
 key=H('armscompanies/shared/side_modules/rail_backed/'+label)
 bb=tuple((library/(f'{oldkey:016x}.'+ext)).read_bytes()for ext in ['unit','gpu','stream']);assets[H('unit'),key]=bb;modules[1,label]=parse(*bb[:2],key)
ar_write(ap,assets,deduplicate_sidecars=True);assert ar_read(ap)==assets

for h in plan['hosts']:
 out=P/'checks'/h['slug'];cpu=(out/'original.unit').read_bytes();gpu=(out/'original.gpu').read_bytes();stream=(out/'original.stream').read_bytes();key=int(h['unit'],16);m=parse(cpu,gpu,key);original=copy.deepcopy(m);tf=m.TransformInfo;n=len(tf.NameHashes)
 mounts=[];parent=next(x['index']for x in h['node_probe']if x['name']=='boss')
 points=[];faces=[]
 for mesh in m.RawMeshes:
  if mesh.LodIndex!=0 or mesh.IsCullingBody():continue
  start=len(points);points.extend(mesh.DEV_Transform@Vector(p)for p in mesh.VertexPositions);faces.extend(tuple(start+i for i in f)for f in mesh.Indices)
 bvh=BVHTree.FromPolygons(points,faces,all_triangles=True)
 for side,sign,node in [('left',-1,0x23569738),('right',1,0xff60dc32)]:
  if h['slug']=='muster':
   i=tf.NameHashes.index(node);world=tf.TransformMatrices[i].ToBlenderMatrix();mounts.append(dict(side=side,index=i,parent=parent,position=list(world.translation),existing_verified_mount_retained=True));continue
  assert node not in tf.NameHashes,(h['name'],'existing native node needs manual review')
  if not h['style']:
   rails=[c for c in h['rail_components']if .010<c['bounds'][1][0]-c['bounds'][0][0]<.018 and .015<c['bounds'][1][2]-c['bounds'][0][2]<.025 and c['bounds'][0][0]*sign>0]
   assert len(rails)==1,(h['name'],side,rails)
   bounds=rails[0]['bounds'];surface=bounds[0][0]if sign<0 else bounds[1][0];cy=(bounds[0][1]+bounds[1][1])/2;cz=(bounds[0][2]+bounds[1][2])/2;samples=[]
  else:
   cy,cz=centers[h['slug']];samples=[]
   for dy in [-.055,-.025,0,.025,.055]:
    for dz in [-.01,0,.01]:
     hit,normal,_,dist=bvh.ray_cast(Vector((sign*.2,cy+dy,cz+dz)),Vector((-sign,0,0)),.2)
     if hit is not None:samples.append(list(hit))
   assert len(samples)>=9,(h['name'],side,'insufficient body contact',samples)
   surface=sign*max(sign*p[0]for p in samples)
  # Centre the module along the measured rail/body band. Added-rail contact
  # plane is 16.234mm behind its unchanged native donor origin.
  world=Matrix.Translation(Vector((surface,cy-.047,cz)))@Matrix.Rotation(sign*math.pi/2,4,'Y')
  if h['style']:world=world@Matrix.Translation(Vector((0,0,.01623418927)))
  local=tf.TransformMatrices[parent].ToBlenderMatrix().inverted()@world
  t=unit.StingrayLocalTransform();t.pos=list(local.translation);r=local.to_3x3().transposed();t.rot.x=list(r[0]);t.rot.y=list(r[1]);t.rot.z=list(r[2]);t.scale=list(local.to_scale())
  entry=copy.deepcopy(tf.TransformEntries[parent]);entry.ParentBone=parent;entry.Incriment=1
  mat=unit.StingrayMatrix4x4();mat.v=[v for row in world.transposed()for v in row]
  tf.Transforms.append(t);tf.TransformEntries.append(entry);tf.TransformMatrices.append(mat);tf.NameHashes.append(node);tf.NumTransforms+=1
  mounts.append(dict(side=side,index=len(tf.NameHashes)-1,parent=parent,position=list(world.translation),body_contact_samples=samples,existing_rail_bounds=bounds if not h['style']else None))
 if h['slug']=='muster':new=cpu;check=m
 elif (out/'mounted.unit').exists():new=(out/'mounted.unit').read_bytes();check=parse(new,gpu,key)
 else:
  m.SerializeGpuData=lambda *a,**kw:None;c=unit.MemoryStream(IOMode='write');g=unit.MemoryStream(IOMode='write')
  with contextlib.redirect_stdout(io.StringIO()):m.Serialize(c,g,manager,True);c.seek(0);m.Serialize(c,g,manager,True)
  new=bytes(c.Data);check=parse(new,gpu,key)
 assert check.TransformInfo.NameHashes[:n]==original.TransformInfo.NameHashes
 for i in range(n):
  assert check.TransformInfo.TransformMatrices[i].v==original.TransformInfo.TransformMatrices[i].v
  assert check.TransformInfo.TransformEntries[i].ParentBone==original.TransformInfo.TransformEntries[i].ParentBone
  for f in ['pos','scale']:assert getattr(check.TransformInfo.Transforms[i],f)==getattr(original.TransformInfo.Transforms[i],f)
  for axis in ['x','y','z']:assert getattr(check.TransformInfo.Transforms[i].rot,axis)==getattr(original.TransformInfo.Transforms[i].rot,axis)
 assert check.BonesRef==original.BonesRef and check.StateMachineRef==original.StateMachineRef and check.MaterialIDs==original.MaterialIDs and check.SectionsIDs==original.SectionsIDs
 for a,b in zip(original.RawMeshes,check.RawMeshes):
  for f in ['VertexPositions','VertexNormals','VertexTangents','VertexBiTangents','VertexUVs','VertexWeights','VertexBoneIndices','VertexColors','Indices']:assert getattr(a,f)==getattr(b,f),(h['name'],f)
  assert a.DEV_Transform==b.DEV_Transform
 h['node_count']=len(check.TransformInfo.NameHashes);h['mounts']=mounts
 (out/'mounted.unit').write_bytes(new);(out/'mounted.gpu').write_bytes(gpu)
 # Overlay only the private body unit in its already declared donor package.
 # This avoids repacking unchanged models/textures and keeps source archives intact.
 package=h['archive'].split('.patch_')[0];overrides.setdefault((h['pack'],package),{})[H('unit'),key]=(new,gpu,stream)
 proof.append(dict(name=h['name'],pack=h['pack'],unit=h['unit'],style=h['style'],original_nodes=n,total_nodes=h['node_count'],mounts=mounts,original_rig_geometry_uv_skin_materials_clips_exact=True,gpu_sha256=hashlib.sha256(gpu).hexdigest(),runtime_verified=False))
 bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
 draw(check,Matrix.Identity(4),'body',(.42,.46,.49,1))
 for side,label in [('left','laser'),('right','flashlight')]:
  i=check.TransformInfo.NameHashes.index(0x23569738 if side=='left'else 0xff60dc32);draw(modules[h['style'],label],check.TransformInfo.TransformMatrices[i].ToBlenderMatrix(),label,(.12,.6,.75,1)if side=='left'else(.45,.7,.2,1))
 lo=Vector([min(v[i]for v in points)for i in range(3)]);hi=Vector([max(v[i]for v in points)for i in range(3)]);center=(lo+hi)/2
 scene=bpy.context.scene;cam=bpy.data.objects.new('Camera',bpy.data.cameras.new('Camera'));scene.collection.objects.link(cam);cam.data.type='ORTHO';cam.data.ortho_scale=(hi.y-lo.y)*1.12;scene.camera=cam
 scene.render.engine='BLENDER_WORKBENCH';scene.display.shading.light='STUDIO';scene.display.shading.color_type='OBJECT';scene.display.shading.show_cavity=True;scene.world.color=(.06,.06,.06);scene.render.resolution_x=1100;scene.render.resolution_y=430;scene.render.resolution_percentage=100
 for side,sign in [('left',-1),('right',1)]:
  if (out/(side+'.png')).exists():continue
  cam.location=center+Vector((sign*2,.25,.32));cam.rotation_euler=(center-cam.location).to_track_quat('-Z','Y').to_euler();scene.render.filepath=str(out/(side+'.png'));bpy.ops.render.render(write_still=True)
 print('VERIFIED',h['name'],h['node_count'],flush=True)
for (pack,package),entries in overrides.items():
 data=P/pack/'build/stage/data';nums=[int(f.name.split('.patch_')[1])for f in data.glob(package+'.patch_*')if re.fullmatch(package+r'\.patch_\d+',f.name)];path=data/(package+'.patch_'+str(max(nums)+1));assert not path.exists();ar_write(path,entries,deduplicate_sidecars=True);assert ar_read(path)==entries
(P/'host-plan.json').write_text(json.dumps(plan,indent=2));(P/'checks/geometry-proof.json').write_text(json.dumps(proof,indent=2));print('ALL',len(proof),'rigs preserve original geometry/animation nodes')
