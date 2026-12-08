from pathlib import Path
import sys,json,zipfile,hashlib,shutil,subprocess,os,concurrent.futures
W=Path.cwd();P=W/'projects/rearmed-side-modules-20261127';B=P/'checks';O=W/'outputs/Rearmed-Side-Modules-Muster-Test';O.mkdir(exist_ok=True)
sys.path.insert(0,'C:/Users/aydan/Documents/Codex/2026-11-12/project-trailblaser/work');from archive_format import read,write,H
R=P/'marlon';stage=R/'build/stage';base=stage/'data/a66d7cf238070ca7.patch_0';assets=read(base);key=(H('unit'),0x34d3d6e1cecf1bdd);cpu,gpu,stream=assets[key]
assert hashlib.sha256(cpu).hexdigest()==json.loads((P/'model/proof.json').read_text())['baseline_cpu_sha256'],'Muster model differs from verified baseline'
assert gpu==(P/'model/muster.gpu').read_bytes()
override=stage/'data/a66d7cf238070ca7.patch_1';new={key:((P/'model/muster.unit').read_bytes(),gpu,stream)}
if override.exists():assert read(override)==new,'archive slot occupied'
else:write(override,new)
A=P/'attachments/build/stage';library=W/'outputs/Reusable-Muster-Rail-Modules'
for p in(library/'data').iterdir():shutil.copy2(p,A/'data'/p.name)
p=A/'hellforge-data.json';data=json.loads(p.read_text());fragment=json.loads((library/'hellforge-data.fragment.json').read_text())['patches'][0]
# The loader needs a declared whole package beneath our prebuilt patch. The
# two native donor units provide that base without requesting another game's
# donor archive; our own models/materials/textures remain in the patch above it.
fragment['resources']=[dict(type='unit',include=['0xE6B6467135035059','0x7441B048B94491FC'])]
index=next((i for i,x in enumerate(data['patches'])if x['package']==fragment['package']),None)
if index is None:data['patches'].append(fragment)
else:data['patches'][index]=fragment
p.write_text(json.dumps(data,indent=2)+'\n')
# Preserve non-test manufacturer behavior, using the existing test sources.
hf=Path('C:/Users/aydan/Documents/hellforgenightly/HellForge');zig=str(hf/'tools/zig/zig.exe');flags=[zig,'cc','-target','x86_64-windows-gnu','-std=c11','-O2','-Wall','-Wextra','-Werror','-I',str(hf/'app/sdk')]
env=os.environ.copy();env.update(ZIG_LOCAL_CACHE_DIR=str(W/'work/zig-local'),ZIG_GLOBAL_CACHE_DIR=str(W/'work/zig-global'))
names=['mg43c_test','mg43c_edit_reset_test','guns_test','field_edit_reset_test','fps_pose_test','animation_route_test','swp_pose_test','category_test','assets_test','verified_fields_test','tick_dispatch_test','support_test']
def test(n):
 links=[]
 if n in ['mg43c_test','mg43c_edit_reset_test','guns_test','field_edit_reset_test']:links=[R/'src/native_compat.c',R/'src/assets.c',R/'src/tick_dispatch.c',W/'work/secondary-category-20261126/policy_stub.c',W/'work/rearmed-fixes-032/safety_stub.c']
 if n in ['fps_pose_test','swp_pose_test','category_test']:links=[R/'src/native_compat.c']
 if n=='support_test':links=[R/'src/native_compat.c',R/'src/tick_dispatch.c']
 exe=B/('marlon_'+n+'.exe');q=subprocess.run(flags+['-UNDEBUG',str(R/'tests'/(n+'.c')),*map(str,links),'-o',str(exe)],env=env,capture_output=True,text=True);r=dict(test=n,compile=q.returncode,output=q.stdout+q.stderr)
 if not q.returncode:q=subprocess.run([str(exe)],capture_output=True,text=True,timeout=60);r.update(exit=q.returncode,output=q.stdout+q.stderr)
 return r
prior=json.loads((B/'marlon-tests.json').read_text())if(B/'marlon-tests.json').exists()else[]
passed={r['test']:r for r in prior if not r['compile']and r.get('exit')==0}
with concurrent.futures.ThreadPoolExecutor(max_workers=3)as pool:results=list(passed.values())+list(pool.map(test,[n for n in names if n not in passed]))
(B/'marlon-tests.json').write_text(json.dumps(results,indent=2));bad=[r for r in results if r['compile']or r.get('exit')];print(json.dumps(bad,indent=2),flush=True);assert not bad
q=subprocess.run(flags+['-shared','-s',*map(str,sorted((R/'src').glob('*.c'))),'-o',str(stage/'marlon_guns.dll')],env=env,capture_output=True,text=True);assert not q.returncode,q.stdout+q.stderr
receipt=json.loads((W/'outputs/Safe-Baselines-20261127/backup-receipt.json').read_text());proof=[]
for slug,label,version,dll in [('marlon','MarlonBRVP','0.3.2.05','marlon_guns.dll'),('attachments','Attachments','0.3.2.15','rearmed_attachments.dll')]:
 stage=P/slug/'build/stage';m=stage/'hellforge-mod.json';manifest=json.loads(m.read_text());manifest['version']=version;manifest['name']='Arms Companies - '+label+' - Rearmed (Muster Side Modules Test)';manifest['description']='Isolated ARM-95 Muster left/right laser and flashlight pilot. Existing stats, animations, attachments, secondary policies and F8 pages retained. Requires the matching Marlon/Attachments side-module test pair.';m.write_text(json.dumps(manifest,indent=2)+'\n')
 row=next(r for r in receipt['packs']if label in r['name']);z=zipfile.ZipFile(row['backup']);original={n:z.read(n)for n in z.namelist()if not n.endswith('/')};prefix=next(n[:-len('hellforge-mod.json')]for n in original if n.endswith('hellforge-mod.json'));original={n[len(prefix):]:b for n,b in original.items()};current={str(p.relative_to(stage)).replace('\\','/'):p.read_bytes()for p in stage.rglob('*')if p.is_file()}
 # The source worktree's old test notes differ from the packaged baseline.
 # Retain the shipped notes byte-for-byte; pilot instructions live beside ZIPs.
 for n in original:
  if n not in current or(n.startswith('README')and current.get(n)!=original[n]):
   (stage/n).parent.mkdir(parents=True,exist_ok=True);(stage/n).write_bytes(original[n]);current[n]=original[n]
 allowed={dll,'hellforge-mod.json'}|({'hellforge-data.json'}if slug=='attachments'else set())
 for n in [n for n in current if n.endswith('.lib')]+['README-CATALOGUE-PROTECTION.txt']:
  if n not in original:current.pop(n,None)
 changed=[n for n in original if n not in current or original[n]!=current[n]];assert set(changed)<=allowed,(slug,'unexpected baseline changes',set(changed)-allowed)
 added=set(current)-set(original);assert added and all(n.startswith('data/')for n in added),(slug,'unexpected extra payload',added)
 out=O/f'Rearmed-{label}-{version}-Muster-Side-Modules-Test.zip'
 with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as dest:
  for n,b in sorted(current.items()):dest.writestr(n,b)
 with zipfile.ZipFile(out)as check:assert check.testzip()is None and {n:check.read(n)for n in check.namelist()}==current
 proof.append(dict(pack=slug,file=out.name,version=version,bytes=out.stat().st_size,sha256=hashlib.sha256(out.read_bytes()).hexdigest(),changed=changed,added=sorted(added),all_other_baseline_files_byte_identical=True,runtime_tested=False))
(O/'package-proof.json').write_text(json.dumps(proof,indent=2));shutil.copy2(P/'model/mount-preview-right.png',O);shutil.copy2(P/'model/mount-preview-left.png',O)
(O/'README.txt').write_text('MUSTER SIDE MODULE PILOT\n\nUse both matching Marlon0.3.2.05 and Attachments0.3.2.15 ZIPs instead of their previous versions. Marin and Royal stay on the backed-up baselines. Only ARM-95 Muster gains Left Rail / Right Rail choices: Nothing, Flashlight, Laser. Other guns retain their existing behavior.\n\nCheck both sides independently, paint and existing optic/muzzle/mag/GP31 choices, preview replacement/removal, select and reopen, restart persistence, native flashlight control, ADS/reload/fire and dropped gun. Multiplayer still needs external tester verification.\n\nExisting rail guns are reserved for direct modules without an added rail; they are not enabled in this first pilot. Desktop BACKUP ZIPs remain untouched.\n')
print(json.dumps(proof,indent=2),flush=True)
