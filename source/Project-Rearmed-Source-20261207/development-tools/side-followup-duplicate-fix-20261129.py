from pathlib import Path
import copy,json
W=Path.cwd();s=(W/'work/rifle-side-rollout-models-20261129.py').read_text();exec(compile(s[:s.index('# The original plain-style')],'helpers','exec'))
P=W/'projects/rearmed-side-followup-20261129';OLD=W/'projects/rearmed-rifle-side-rollout-20261129';entries=ar_read(OLD/'marin/build/stage/data/9ba626afa44a3aa3.patch_0');out={};proof=[]
for slug,key in [('fal_battle_rifle',0x58cf163edbd094ae),('br70_mandate',0x3555d546fb7052f3)]:
 cpu,gpu,stream=entries[H('unit'),key];m=parse(cpu,gpu,key);before=copy.deepcopy(m);source=parse((OLD/'checks'/slug/'mounted.unit').read_bytes(),gpu,key);tf=m.TransformInfo;n=len(tf.NameHashes);assert source.TransformInfo.NameHashes[:n]==tf.NameHashes and len(source.TransformInfo.NameHashes)==n+2
 for field in ['Transforms','TransformMatrices','TransformEntries','NameHashes']:getattr(tf,field).extend(copy.deepcopy(getattr(source.TransformInfo,field)[n:]))
 tf.NumTransforms+=2;m.SerializeGpuData=lambda *a,**kw:None;c=unit.MemoryStream(IOMode='write');g=unit.MemoryStream(IOMode='write')
 with contextlib.redirect_stdout(io.StringIO()):m.Serialize(c,g,manager,True);c.seek(0);m.Serialize(c,g,manager,True)
 new=bytes(c.Data);check=parse(new,gpu,key)
 assert check.MaterialIDs==before.MaterialIDs and check.StateMachineRef==before.StateMachineRef and check.BonesRef==before.BonesRef and check.SectionsIDs==before.SectionsIDs
 for i in range(n):
  assert check.TransformInfo.TransformMatrices[i].v==before.TransformInfo.TransformMatrices[i].v
  for field in ['pos','scale']:assert getattr(check.TransformInfo.Transforms[i],field)==getattr(before.TransformInfo.Transforms[i],field)
  for axis in ['x','y','z']:assert getattr(check.TransformInfo.Transforms[i].rot,axis)==getattr(before.TransformInfo.Transforms[i].rot,axis)
 for a,b in zip(before.RawMeshes,check.RawMeshes):
  for f in ['VertexPositions','VertexNormals','VertexTangents','VertexBiTangents','VertexUVs','VertexWeights','VertexBoneIndices','VertexColors','Indices']:assert getattr(a,f)==getattr(b,f)
 out[H('unit'),key]=(new,gpu,stream);proof.append(dict(slug=slug,duplicate_package='9ba626afa44a3aa3',old_nodes=n,new_nodes=n+2,duplicate_original_geometry_rig_materials_and_gpu_retained=True))
dest=P/'marin/build/stage/data/9ba626afa44a3aa3.patch_18';assert not dest.exists();ar_write(dest,out,deduplicate_sidecars=True);assert ar_read(dest)==out
(P/'checks/duplicate-model-fix.json').write_text(json.dumps(proof,indent=2));print('Duplicate package overrides verified',len(out),flush=True)
