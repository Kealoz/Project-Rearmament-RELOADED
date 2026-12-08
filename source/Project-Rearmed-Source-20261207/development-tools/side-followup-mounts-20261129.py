from pathlib import Path
import json,struct,re,shutil
W=Path.cwd();OLD=W/'projects/rearmed-rifle-side-rollout-20261129'
s=(W/'work/rifle-side-rollout-models-20261129.py').read_text();exec(compile(s[:s.index('# The original plain-style')],'helpers','exec'))
P=W/'projects/rearmed-side-followup-20261129';plan=json.loads((P/'host-plan.json').read_text());O=P/'checks/mounts';O.mkdir(parents=True,exist_ok=True)
assets=ar_read(OLD/'attachments/build/stage/data/4f9d32adec64bac5.patch_0');modules={}
for style,label,key in [(1,'laser',0xcaeb2bed8fdb2744),(1,'flashlight',0x762a710b5e6136af)]:modules[style,label]=parse(*assets[H('unit'),key][:2],key)
adjust={'br36_inflictor':(0,0,-.025),'br36c_inflictor':(0,0,-.025),'carbine':(0,-.025,-.015),'swp45':(0,0,-.070)}
# The SMG slug is taken from the host record rather than assumed.
for h in plan['hosts']:
 if 'SWP' in h['name']:adjust[h['slug']]=adjust.pop('swp45')
proof=[]
for h in plan['hosts']:
 if h['slug']not in adjust:continue
 out=O/h['slug'];out.mkdir(exist_ok=True);origin=OLD/'checks'/h['slug'];cpu=(origin/'mounted.unit').read_bytes();gpu=(origin/'mounted.gpu').read_bytes();m=parse(cpu,gpu,int(h['unit'],16));tf=m.TransformInfo;n=len(tf.NameHashes);changed=bytearray(cpu);allowed=set();mounts=[]
 for side,node in [('left',0x23569738),('right',0xff60dc32)]:
  i=tf.NameHashes.index(node);parent=tf.TransformEntries[i].ParentBone;world=tf.TransformMatrices[i].ToBlenderMatrix().copy();before=list(world.translation);world.translation+=Vector(adjust[h['slug']]);local=tf.TransformMatrices[parent].ToBlenderMatrix().inverted()@world;base=m.TransformInfoOffset+16
  for at,values in [(base+64*i+36,local.translation),(base+64*n+64*i+48,world.translation)]:struct.pack_into('<3f',changed,at,*values);allowed.update(range(at,at+12))
  mounts.append(dict(side=side,index=i,parent=parent,before=before,after=list(world.translation)))
 assert len(cpu)==len(changed)and all(a==b or i in allowed for i,(a,b)in enumerate(zip(cpu,changed)))
 check=parse(changed,gpu,int(h['unit'],16))
 for i in range(n-2):assert check.TransformInfo.TransformMatrices[i].v==m.TransformInfo.TransformMatrices[i].v
 (out/'mounted.unit').write_bytes(changed)
 package=h['archive'].split('.patch_')[0];paths=[f for f in(OLD/h['pack']/'build/stage/data').glob(package+'.patch_*')if re.fullmatch(package+r'\.patch_\d+',f.name)];source=max(paths,key=lambda f:int(f.name.split('.patch_')[1]));dest=P/h['pack']/'build/stage/data'/source.name;dest.parent.mkdir(parents=True,exist_ok=True)
 original_entries=ar_read(source)
 if not dest.exists():
  # Copy the complete archive triplet, never just its CPU table.
  ar_write(dest,original_entries,deduplicate_sidecars=True)
 entries=ar_read(dest)
 # Resource payload checks must use the actual destination archive, not
 # a separate .gpu file used only by the Blender preview.
 assert set(entries)==set(original_entries)
 for resource in entries:
  assert entries[resource][1:]==original_entries[resource][1:],('GPU/stream sidecar missing or changed',dest,resource)
 key=H('unit'),int(h['unit'],16);assert len(entries[key][0])==len(cpu) and all(a==b or i in allowed for i,(a,b)in enumerate(zip(cpu,entries[key][0])));entries[key]=(bytes(changed),*entries[key][1:]);ar_write(dest,entries,deduplicate_sidecars=True);assert ar_read(dest)==entries
 proof.append(dict(name=h['name'],slug=h['slug'],pack=h['pack'],archive='data/'+source.name,mounts=mounts,changed_bytes_only_new_node_position_fields=True,gpu_geometry_and_all_original_nodes_exact=True))
 bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False);draw(check,Matrix.Identity(4),'body',(.42,.46,.49,1))
 for side,label in [('left','laser'),('right','flashlight')]:
  i=check.TransformInfo.NameHashes.index(0x23569738 if side=='left'else 0xff60dc32);draw(modules[1,label],check.TransformInfo.TransformMatrices[i].ToBlenderMatrix(),label,(.12,.6,.75,1)if side=='left'else(.45,.7,.2,1))
 points=[mesh.DEV_Transform@Vector(v)for mesh in check.RawMeshes if mesh.LodIndex==0 and mesh.Indices for v in mesh.VertexPositions];lo=Vector([min(v[i]for v in points)for i in range(3)]);hi=Vector([max(v[i]for v in points)for i in range(3)]);center=(lo+hi)/2
 scene=bpy.context.scene;cam=bpy.data.objects.new('Camera',bpy.data.cameras.new('Camera'));scene.collection.objects.link(cam);cam.data.type='ORTHO';cam.data.ortho_scale=(hi.y-lo.y)*1.15;scene.camera=cam;scene.render.engine='BLENDER_WORKBENCH';scene.display.shading.light='STUDIO';scene.display.shading.color_type='OBJECT';scene.display.shading.show_cavity=True;scene.world.color=(.06,.06,.06);scene.render.resolution_x=1100;scene.render.resolution_y=430;scene.render.resolution_percentage=100
 for side,sign in [('left',-1),('right',1)]:
  cam.location=center+Vector((sign*2,.25,.15));cam.rotation_euler=(center-cam.location).to_track_quat('-Z','Y').to_euler();scene.render.filepath=str(out/(side+'.png'));bpy.ops.render.render(write_still=True)
 print('MOUNT CORRECTION',h['name'],adjust[h['slug']],flush=True)
assert len(proof)==4
(O/'proof.json').write_text(json.dumps(proof,indent=2))
