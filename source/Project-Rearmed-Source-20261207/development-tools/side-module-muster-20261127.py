from pathlib import Path
import copy,json,math,hashlib,sys,struct
W=Path.cwd();P=W/'projects/rearmed-side-modules-20261127';O=P/'model';O.mkdir(exist_ok=True)
s=(W/'work/rail-modules-20261127/probe.py').read_text();exec(compile(s[:s.index("m=model('muster'")],'helpers','exec'))
from mathutils.bvhtree import BVHTree
sys.path.insert(0,'C:/Users/aydan/Documents/Codex/2026-11-12/project-trailblaser/work');from archive_format import read as archive_read,H
native=archive_read(P/'marlon/build/stage/data/a66d7cf238070ca7.patch_0')[H('unit'),0x34d3d6e1cecf1bdd]
m=unit.StingrayMeshFile();m.NameHash=0x34d3d6e1cecf1bdd;m.LoadMaterialSlotNames=False
with contextlib.redirect_stdout(io.StringIO()):m.Serialize(unit.MemoryStream(native[0]),unit.MemoryStream(native[1]),manager)
original=copy.deepcopy(m);tf=m.TransformInfo;n=len(tf.NameHashes)
assert 0x23569738 not in tf.NameHashes and 0xff60dc32 not in tf.NameHashes
parent=tf.NameHashes.index(unit.murmur32_hash(b'boss'));assert parent==13
points=[];faces=[]
for mesh in m.RawMeshes:
 if mesh.LodIndex!=0:continue
 start=len(points);points.extend(mesh.DEV_Transform@Vector(p)for p in mesh.VertexPositions);faces.extend(tuple(start+i for i in face)for face in mesh.Indices)
bvh=BVHTree.FromPolygons(points,faces,all_triangles=True)
proof={'entity':'34d3d6e1cecf1bdd','original_nodes':n,'mounts':[]}
# Both mounts occupy the forward handguard, clear of the receiver and bolt.
# Sample the actual skin rather than guessing its side-to-side thickness.
for side,sign in [('left',-1),('right',1)]:
 samples=[]
 for y in [.35,.38,.41,.44]:
  for z in [.091,.104,.117]:
   hit,normal,_,distance=bvh.ray_cast(Vector((sign*.15,y,z)),Vector((-sign,0,0)),.15)
   if hit is not None:samples.append(list(hit))
 assert len(samples)>=8,(side,samples)
 surface=sign*max(sign*p[0]for p in samples)
 rot=Matrix.Rotation(sign*math.pi/2,4,'Y');world=Matrix.Translation(Vector((surface,.35,.104)))@rot@Matrix.Translation(Vector((0,0,.01623418927)))
 local=tf.TransformMatrices[parent].ToBlenderMatrix().inverted()@world
 t=unit.StingrayLocalTransform();t.pos=list(local.translation);r=local.to_3x3().transposed();t.rot.x=list(r[0]);t.rot.y=list(r[1]);t.rot.z=list(r[2]);t.scale=list(local.to_scale())
 entry=copy.deepcopy(tf.TransformEntries[parent]);entry.ParentBone=parent;entry.Incriment=1
 matrix=unit.StingrayMatrix4x4();matrix.v=[v for row in world.transposed()for v in row]
 name='attach_rail_'+side;native_hash=0x23569738 if side=='left' else 0xff60dc32
 tf.Transforms.append(t);tf.TransformEntries.append(entry);tf.TransformMatrices.append(matrix);tf.NameHashes.append(native_hash);tf.NumTransforms+=1
 proof['mounts'].append(dict(name=name,native_name_hash=f'{native_hash:08x}',index=len(tf.NameHashes)-1,parent=parent,surface_samples=samples,surface_x=surface,position=list(world.translation),matrix=[list(row)for row in world]))
# CPU-only serializer retains the exact original vertex stream and clip bindings.
gpu=native[1];m.SerializeGpuData=lambda *a,**kw:None;c=unit.MemoryStream(IOMode='write');g=unit.MemoryStream(IOMode='write')
with contextlib.redirect_stdout(io.StringIO()):
 m.Serialize(c,g,manager,True);c.seek(0);m.Serialize(c,g,manager,True)
 check=unit.StingrayMeshFile();check.NameHash=m.NameHash;check.LoadMaterialSlotNames=False;check.Serialize(unit.MemoryStream(c.Data),unit.MemoryStream(gpu),manager)
assert check.TransformInfo.NameHashes[:n]==original.TransformInfo.NameHashes
assert check.TransformInfo.NameHashes[n:]==[0x23569738,0xff60dc32]
for i in range(n):
 assert check.TransformInfo.TransformEntries[i].ParentBone==original.TransformInfo.TransformEntries[i].ParentBone
 assert check.TransformInfo.TransformMatrices[i].v==original.TransformInfo.TransformMatrices[i].v
 for field in ['pos','scale']:assert getattr(check.TransformInfo.Transforms[i],field)==getattr(original.TransformInfo.Transforms[i],field)
 for axis in ['x','y','z']:assert getattr(check.TransformInfo.Transforms[i].rot,axis)==getattr(original.TransformInfo.Transforms[i].rot,axis)
assert check.BonesRef==original.BonesRef and check.StateMachineRef==original.StateMachineRef and check.MaterialIDs==original.MaterialIDs and check.SectionsIDs==original.SectionsIDs
for a,b in zip(original.RawMeshes,check.RawMeshes):
 for field in ['VertexPositions','VertexNormals','VertexTangents','VertexBiTangents','VertexUVs','VertexWeights','VertexBoneIndices','VertexColors','Indices']:assert getattr(a,field)==getattr(b,field),field
 assert a.DEV_Transform==b.DEV_Transform
(O/'muster.unit').write_bytes(c.Data);(O/'muster.gpu').write_bytes(gpu)
proof.update(total_nodes=len(check.TransformInfo.NameHashes),baseline_cpu_sha256=hashlib.sha256(native[0]).hexdigest(),original_rig_preserved=True,geometry_uv_skin_materials_preserved=True,gpu_sha256=hashlib.sha256(gpu).hexdigest(),runtime_tested=False)
(O/'proof.json').write_text(json.dumps(proof,indent=2));print(json.dumps(proof))
