from pathlib import Path
import shutil,json,zipfile,subprocess,os
w=Path.cwd();base=w/'projects/rearmed-side-startup-retry-20261130';p=w/'projects/rearmed-side-startup-isolation-20261130';p.mkdir(exist_ok=True);shutil.copytree(base/'attachments/src',p/'src',dirs_exist_ok=True);(p/'build').mkdir(exist_ok=True)
(p/'AGENTS.md').write_text('Diagnostic isolation only: retain identical entity/attachment registrations and all assets from Attachments 0.3.2.22, but disable side-module event subscriptions, native hooks and runtime work. Do not call this a fix. Do not modify or remove saved layouts. Preserve other installed packs and all baseline outputs.\n')
f=p/'src/side_module.cpp';s=f.read_text();needle='if(!register_rails(owner))return 0;return !api->on';assert needle in s;s=s.replace(needle,'if(!register_rails(owner))return 0;if(hf->version>=20){api->log(owner,"DIAGNOSTIC: side entity registrations retained; all side-module hooks, events, preview UI and runtime disabled for startup isolation");return 1;}return !api->on');f.write_text(s)
hf=Path('C:/Users/aydan/Documents/hellforgenightly/HellForge');zig=hf/'tools/zig/zig.exe';sdk=hf/'app/sdk';env=os.environ.copy();env.update(ZIG_LOCAL_CACHE_DIR=str(w/'work/zig-local'),ZIG_GLOBAL_CACHE_DIR=str(w/'work/zig-global'));objects=[]
def run(args):
 r=subprocess.run(list(map(str,args)),capture_output=True,text=True,env=env);assert r.returncode==0,r.stdout+r.stderr
for f in sorted((p/'src').glob('*.c'))+sorted((p/'src').glob('*.cpp')):
 o=p/'build'/(f.stem+'.o');run([zig,'c++' if f.suffix=='.cpp'else'cc','-target','x86_64-windows-gnu','-std=c++17'if f.suffix=='.cpp'else'-std=c11','-O2','-Wall','-Wextra','-Werror','-I',sdk,'-c',f,'-o',o]);objects.append(o)
dll=p/'build/rearmed_attachments.dll';run([zig,'c++','-target','x86_64-windows-gnu','-shared','-s',*objects,'-o',dll]);print('Strict compilation passed',len(objects),'units',flush=True)
basezip=w/'outputs/Rearmed-Attachments-Startup-Retry-Test/Rearmed-Attachments-0.3.2.22-Startup-Retry-Test.zip';out=w/'outputs/Rearmed-Attachments-Startup-Isolation-Test';out.mkdir(exist_ok=True);dest=out/'Rearmed-Attachments-0.3.2.23-Side-Hooks-OFF-DIAGNOSTIC.zip';changes=[]
with zipfile.ZipFile(basezip)as src,zipfile.ZipFile(dest,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as target:
 for entry in src.infolist():
  data=src.read(entry.filename)
  if entry.filename=='rearmed_attachments.dll':data=dll.read_bytes()
  elif entry.filename=='hellforge-mod.json':
   m=json.loads(data);m.update(version='0.3.2.23',name='Arms Companies - Attachments - Rearmed (Side Hooks OFF Diagnostic)',description='DIAGNOSTIC ONLY. Same registrations/assets as 0.3.2.22; side-module hooks/events/runtime disabled to isolate startup stalls. Side attachment menus/visuals intentionally unavailable.');data=(json.dumps(m,indent=2)+'\n').encode()
  if data!=src.read(entry.filename):changes.append(entry.filename)
  target.writestr(entry.filename,data)
 target.writestr('README-STARTUP-ISOLATION.txt','Diagnostic only: side attachment registrations and all packaged assets are retained, but side hooks, UI, events and runtime are disabled. Other GP31/magazine/optic attachment code is retained. Side modules will not appear with this candidate. It isolates the side subsystem; it does not clear the other attachment code if a stall remains. A single successful launch is not proof: compare repeated launches with the same other packs/settings. The installed candidate is still 0.3.2.22 unless separately switched. No saved layouts are deleted or migrated.\n')
assert set(changes)=={'rearmed_attachments.dll','hellforge-mod.json'}
(p/'package-proof.json').write_text(json.dumps(dict(changed=changes,registration_source_unchanged=True,all_assets_byte_identical=True,installed=False,source_difference='Side init returns after register_rails before subscriptions or hooks',translation_units=13),indent=2))
print(dest)
