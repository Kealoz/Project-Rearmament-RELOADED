from pathlib import Path
import json,math
W=Path.cwd();P=W/'projects/rearmed-side-modules-20261127';s=(W/'work/rail-modules-20261127/probe.py').read_text();exec(compile(s[:s.index("m=model('muster'")],'helpers','exec'))
for obj in list(bpy.data.objects):bpy.data.objects.remove(obj,do_unlink=True)
def add(m,prefix,transform,color):
 raws=[x for x in m.RawMeshes if x.LodIndex==0]or[m.RawMeshes[-1]]
 for i,r in enumerate(raws):
  mesh=bpy.data.meshes.new(prefix+str(i));mesh.from_pydata([transform@(r.DEV_Transform@Vector(v))for v in r.VertexPositions],[],r.Indices);mesh.update();obj=bpy.data.objects.new(prefix+str(i),mesh);bpy.context.collection.objects.link(obj);obj.color=color
m=model('muster',0x34d3d6e1cecf1bdd);add(m,'Muster',Matrix.Identity(4),(.31,.34,.37,1))
proof=json.loads((P/'model/proof.json').read_text());library=W/'outputs/Reusable-Muster-Rail-Modules/native'
for side,label,key,color in [('left','laser',0x1edb27a44ac2de20,(.18,.42,.32,1)),('right','flashlight',0x098d37dfa9b3f957,(.35,.42,.62,1))]:
 module=unit.StingrayMeshFile();module.NameHash=key;module.LoadMaterialSlotNames=False
 with contextlib.redirect_stdout(io.StringIO()):module.Serialize(unit.MemoryStream((library/(f'{key:016x}.unit')).read_bytes()),unit.MemoryStream((library/(f'{key:016x}.gpu')).read_bytes()),manager)
 mount=next(x for x in proof['mounts']if x['name'].endswith(side));add(module,label,Matrix(mount['matrix']),color)
scene=bpy.context.scene;scene.render.engine='BLENDER_WORKBENCH';scene.render.resolution_x=1400;scene.render.resolution_y=850;scene.render.resolution_percentage=100
scene.world.color=(.035,.035,.035);scene.display.shading.light='STUDIO';scene.display.shading.color_type='OBJECT';scene.display.shading.show_shadows=True;scene.display.shading.show_cavity=True;scene.display.shading.background_type='WORLD'
cam_data=bpy.data.cameras.new('Camera');cam=bpy.data.objects.new('Camera',cam_data);bpy.context.collection.objects.link(cam);scene.camera=cam;cam_data.type='ORTHO';cam_data.ortho_scale=1.13
for side,location in [('right',(1.6,1.2,.8)),('left',(-1.6,1.2,.8))]:
 cam.location=Vector(location);target=Vector((0,.22,.08));cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler();scene.render.filepath=str(P/'model'/('mount-preview-'+side+'.png'));bpy.ops.render.render(write_still=True)
print('Rendered both side-module fits')
