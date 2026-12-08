from pathlib import Path
import subprocess,os,json,concurrent.futures,sys
W=Path.cwd();P=W/'projects/rearmed-side-startup-retry-20261130';S=P/'attachments/src';B=P/'checks/build';B.mkdir(exist_ok=True)
hf=Path('C:/Users/aydan/Documents/hellforgenightly/HellForge');zig=str(hf/'tools/zig/zig.exe');sdk=str(hf/'app/sdk')
env=os.environ.copy();env.update(ZIG_LOCAL_CACHE_DIR=str(W/'work/zig-local'),ZIG_GLOBAL_CACHE_DIR=str(W/'work/zig-global'))
c=[zig,'cc','-target','x86_64-windows-gnu','-std=c11','-O2','-Wall','-Wextra','-Werror','-I',sdk];cpp=[zig,'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra','-Werror','-I',sdk]
def call(args):
 q=subprocess.run(list(map(str,args)),env=env,capture_output=True,text=True);assert q.returncode==0,q.stdout+q.stderr;return q
def compile_pack(pack):
 src=P/pack/'src';stage=P/pack/'build/stage';dest=B/pack;dest.mkdir(exist_ok=True)
 objects=[]
 for f in sorted(src.glob('*.c'))+sorted(src.glob('*.cpp')):
  o=dest/(f.stem+'.o');call((cpp if f.suffix=='.cpp'else c)+['-c',f,'-o',o]);objects.append(o)
 dll='rearmed_attachments.dll'if pack=='attachments'else('marin_guns.dll'if pack=='marin'else pack+'_guns.dll')
 call([zig,'c++'if pack=='attachments'else'cc','-target','x86_64-windows-gnu','-shared','-s',*objects,'-o',stage/dll]);print('DLL PASS',pack,len(objects),'units',flush=True);return dict(pack=pack,translation_units=len(objects),strict_compile=True,dll=dll)
with concurrent.futures.ThreadPoolExecutor(max_workers=3)as pool:built=list(pool.map(compile_pack,['attachments']))
(B/'production.json').write_text(json.dumps(built,indent=2))

names=['preview_test','preview_compose_test','child_guard_test','delta_test','behavior_test','runtime_test','menu_test','registry_test','scope_rollout_test','native_menu_test','labels_test','dune_scope_test','side_contract_test','side_control_test','side_preview_test','side_rollout_test','grip_pose_test','side_paint_test','side_paint_runtime_test','side_model_records_test','side_startup_test']
(B/'side_stub.c').write_text('''#include <stdint.h>
int pack_side_preview_paint(uint64_t h,void*r){(void)h;(void)r;return 0;}
int pack_side_init(const void*a,void*b){(void)a;(void)b;return 1;}
unsigned pack_side_defaults(uint32_t w,uint32_t*o,unsigned c){(void)w;(void)o;(void)c;return 0;}
unsigned pack_side_choices(uint32_t w,uint32_t m,uint32_t*o,unsigned c){(void)w;(void)m;(void)o;(void)c;return 0;}
uint32_t pack_side_list_mask(uint32_t w,uint32_t m){(void)w;return m;}
''')
def test(n):
 iscpp=n.startswith('side_');src=P/'attachments/tests'/(n+('.cpp'if iscpp else'.c'));exe=B/(n+'.exe')
 links=[]if iscpp else[W/'work/rearmed-fixes-032/safety_stub.c',B/'side_stub.c']
 q=subprocess.run(list(map(str,(cpp if iscpp else c)+['-UNDEBUG',src,*links,'-o',exe])),env=env,capture_output=True,text=True);r=dict(test=n,compile=q.returncode,output=q.stdout+q.stderr,runs=[])
 if not q.returncode:
  for args in ([[],['partial'],['partial','none']]if n=='delta_test'else[[]]):
   q=subprocess.run([str(exe),*args],capture_output=True,text=True,timeout=60);r['runs'].append(dict(args=args,exit=q.returncode,output=q.stdout+q.stderr))
 print('TEST',n,'PASS'if not r['compile']and all(not x['exit']for x in r['runs'])else'FAIL',flush=True);return r
with concurrent.futures.ThreadPoolExecutor(max_workers=3)as pool:results=list(pool.map(test,names))
(B/'attachment-tests.json').write_text(json.dumps(results,indent=2));bad=[r for r in results if r['compile']or not r['runs']or any(t['exit']for t in r['runs'])];assert not bad,json.dumps(bad,indent=2)
print('ALL SHARED CONTROLLER TESTS PASS',flush=True)
