from pathlib import Path
import json,struct,re
W=Path.cwd();s=(W/'work/rifle-side-rollout-models-20261129.py').read_text();exec(compile(s[:s.index("for h in plan['hosts']:")],'model-helpers','exec'))
proof=json.loads((P/'checks/geometry-proof.json').read_text())
adjust={'br36c_inflictor':(0,-.055,0),'carbine':(0,-.04,0),'quorum':(0,-.035,0),'justice':(-.006,0,0)}
for h in plan['hosts']:
 if h['slug']not in adjust:continue
 out=P/'checks'/h['slug'];cpu=(out/'mounted.unit').read_bytes();gpu=(out/'mounted.gpu').read_bytes();m=parse(cpu,gpu,int(h['unit'],16));tf=m.TransformInfo;n=len(tf.NameHashes);changed=bytearray(cpu);allowed=set();edited=[]
 for side,node in [('left',0x23569738),('right',0xff60dc32)]:
  if h['slug']=='justice'and side=='right':continue
  i=tf.NameHashes.index(node);parent=tf.TransformEntries[i].ParentBone;world=tf.TransformMatrices[i].ToBlenderMatrix().copy();before=list(world.translation);world.translation+=Vector(adjust[h['slug']]);local=tf.TransformMatrices[parent].ToBlenderMatrix().inverted()@world
  base=m.TransformInfoOffset+16
  for at,values in [(base+64*i+36,local.translation),(base+64*n+64*i+48,world.translation)]:struct.pack_into('<3f',changed,at,*values);allowed.update(range(at,at+12))
  for mount in h['mounts']:
   if mount['side']==side:mount['previous_position']=before;mount['position']=list(world.translation);mount['visual_clearance_adjustment_m']=adjust[h['slug']]
  edited.append(side)
 assert all(a==b or i in allowed for i,(a,b)in enumerate(zip(cpu,changed)))
 check=parse(changed,gpu,int(h['unit'],16));assert check.MaterialIDs==m.MaterialIDs and check.StateMachineRef==m.StateMachineRef and check.BonesRef==m.BonesRef
 for i in range(n-2):assert check.TransformInfo.TransformMatrices[i].v==m.TransformInfo.TransformMatrices[i].v
 (out/'mounted.unit').write_bytes(changed)
 package=h['archive'].split('.patch_')[0];paths=[f for f in(P/h['pack']/'build/stage/data').glob(package+'.patch_*')if re.fullmatch(package+r'\.patch_\d+',f.name)];path=max(paths,key=lambda f:int(f.name.split('.patch_')[1]));aa=ar_read(path);key=H('unit'),int(h['unit'],16);assert aa[key][0]==cpu;aa[key]=(bytes(changed),*aa[key][1:]);ar_write(path,aa,deduplicate_sidecars=True);assert ar_read(path)==aa
 row=next(r for r in proof if r['unit']==h['unit']);row['mounts']=h['mounts'];row['visual_clearance_correction']=dict(sides=edited,translation_m=adjust[h['slug']],all_original_nodes_gpu_and_geometry_unchanged=True)
 bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False);draw(check,Matrix.Identity(4),'body',(.42,.46,.49,1))
 for side,label in [('left','laser'),('right','flashlight')]:
  i=check.TransformInfo.NameHashes.index(0x23569738 if side=='left'else 0xff60dc32);draw(modules[h['style'],label],check.TransformInfo.TransformMatrices[i].ToBlenderMatrix(),label,(.12,.6,.75,1)if side=='left'else(.45,.7,.2,1))
 points=[mesh.DEV_Transform@Vector(v)for mesh in check.RawMeshes if mesh.LodIndex==0 and mesh.Indices for v in mesh.VertexPositions];lo=Vector([min(v[i]for v in points)for i in range(3)]);hi=Vector([max(v[i]for v in points)for i in range(3)]);center=(lo+hi)/2
 scene=bpy.context.scene;cam=bpy.data.objects.new('Camera',bpy.data.cameras.new('Camera'));scene.collection.objects.link(cam);cam.data.type='ORTHO';cam.data.ortho_scale=(hi.y-lo.y)*1.12;scene.camera=cam;scene.render.engine='BLENDER_WORKBENCH';scene.display.shading.light='STUDIO';scene.display.shading.color_type='OBJECT';scene.display.shading.show_cavity=True;scene.world.color=(.06,.06,.06);scene.render.resolution_x=1100;scene.render.resolution_y=430;scene.render.resolution_percentage=100
 for side,sign in [('left',-1),('right',1)]:
  cam.location=center+Vector((sign*2,.25,.32));cam.rotation_euler=(center-cam.location).to_track_quat('-Z','Y').to_euler();scene.render.filepath=str(out/(side+'.png'));bpy.ops.render.render(write_still=True)
 print('FIT CORRECTED',h['name'],edited,flush=True)
(P/'host-plan.json').write_text(json.dumps(plan,indent=2));(P/'checks/geometry-proof.json').write_text(json.dumps(proof,indent=2))
