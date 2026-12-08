from pathlib import Path
import subprocess,os,json,zipfile,hashlib,sys,concurrent.futures
W=Path.cwd();P=W/'projects/rearmed-side-modules-20261127';S=P/'attachments/src';B=P/'checks';B.mkdir(exist_ok=True)
hf=Path('C:/Users/aydan/Documents/hellforgenightly/HellForge');zig=str(hf/'tools/zig/zig.exe');sdk=str(hf/'app/sdk')
env=os.environ.copy();env.update(ZIG_LOCAL_CACHE_DIR=str(W/'work/zig-local'),ZIG_GLOBAL_CACHE_DIR=str(W/'work/zig-global'))
def call(args):
 q=subprocess.run(args,env=env,capture_output=True,text=True);print(q.stdout+q.stderr,flush=True);assert not q.returncode,args;return q
if not(B/'baseline-proof.json').exists():
 receipt=json.loads((W/'outputs/Safe-Baselines-20261127/backup-receipt.json').read_text());proof=[]
 for slug,label,dll in [('attachments','Attachments','rearmed_attachments.dll'),('marlon','MarlonBRVP','marlon_guns.dll')]:
  row=next(r for r in receipt['packs']if label in r['name']);z=zipfile.ZipFile(row['backup']);target=next(n for n in z.namelist()if n.endswith('/'+dll)or n==dll);original=z.read(target);source=(P/slug/'build/stage'/dll).read_bytes();assert source==original,(slug,'source DLL does not match installed baseline')
  proof.append(dict(pack=slug,dll=dll,sha256=hashlib.sha256(source).hexdigest(),matches_installed_baseline=True))
 (B/'baseline-proof.json').write_text(json.dumps(proof,indent=2))
proof=json.loads((P/'model/proof.json').read_text());sys.path.insert(0,str(W/'projects/rearmed-clean/tools'));from sdk_hash import resource_hash as H
assert [m['native_name_hash'] for m in proof['mounts']]==['23569738','ff60dc32'], 'Native preview/runtime mount names must match exactly'
(S/'side_model_generated.h').write_text('#pragma once\n#define MUSTER_SIDE_NODE_COUNT '+str(proof['total_nodes'])+'u\n#define SIDE_MODULE_PACKAGE 0x'+format(H('armscompanies/shared/side_modules/muster_rail/assets'),'016x')+'ull\n')
p=S/'side_queue.c';t=p.read_text().replace('pack_side_preview_queue_model','pack_side_preview_queue');p.write_text(t)
flags=[zig,'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra','-Werror','-I',sdk]
call(flags+['-c',str(S/'side_module.cpp'),'-o',str(B/'side_module.o')])
print('Side controller C++ compilation passed')
cflags=[zig,'cc','-target','x86_64-windows-gnu','-std=c11','-O2','-Wall','-Wextra','-Werror','-I',sdk]
names=['preview_test','preview_compose_test','child_guard_test','delta_test','behavior_test','runtime_test','menu_test','registry_test','scope_rollout_test','native_menu_test','labels_test','dune_scope_test']
def test(n):
 cpp=n.startswith('side_');exe=B/(n+'.exe');source=P/'attachments/tests'/(n+('.cpp'if cpp else'.c'))
 links=[]if cpp else[W/'work/rearmed-fixes-032/safety_stub.c',B/'side_stub.c']
 q=subprocess.run((flags if cpp else cflags)+['-UNDEBUG',str(source)]+[str(p)for p in links]+['-o',str(exe)],env=env,capture_output=True,text=True);r=dict(test=n,compile=q.returncode,output=q.stdout+q.stderr,runs=[])
 if not q.returncode:
  for args in ([[],['partial'],['partial','none']]if n=='delta_test'else[[]]):
   q=subprocess.run([str(exe),*args],capture_output=True,text=True,timeout=60);r['runs'].append(dict(args=args,exit=q.returncode,output=q.stdout+q.stderr))
 return r
prior=json.loads((B/'tests.json').read_text())if '--retry' in sys.argv and(B/'tests.json').exists()else[]
passed={r['test']:r for r in prior if not r['compile']and r['runs']and not any(t['exit']for t in r['runs'])}
with concurrent.futures.ThreadPoolExecutor(max_workers=3)as pool:
 fresh=list(pool.map(test,[n for n in names+['side_contract_test','side_control_test','side_preview_test']if n not in passed]))
results=list(passed.values())+fresh
(B/'tests.json').write_text(json.dumps(results,indent=2));bad=[r for r in results if r['compile']or any(t['exit']for t in r['runs'])];print(json.dumps(bad,indent=2),flush=True);assert not bad
def obj(p):
 out=B/(p.stem+'.o');q=subprocess.run(cflags+['-c',str(p),'-o',str(out)],env=env,capture_output=True,text=True);return(out,q.returncode,q.stdout+q.stderr)
with concurrent.futures.ThreadPoolExecutor(max_workers=3)as pool:objects=list(pool.map(obj,sorted(S.glob('*.c'))))
bad=[dict(file=str(p),output=t)for p,rc,t in objects if rc];print(json.dumps(bad,indent=2),flush=True);assert not bad
call([zig,'c++','-target','x86_64-windows-gnu','-shared','-s',*[str(p)for p,_,_ in objects],str(B/'side_module.o'),'-o',str(P/'attachments/build/stage/rearmed_attachments.dll')])
print('PASS: fifteen attachment/controller suites and strict production DLL')
