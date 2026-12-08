import re
from pathlib import Path
exec(Path('work/rifle-side-rollout-build-20261129.py').read_text().split('with concurrent.futures.ThreadPoolExecutor')[0])
stubs=B/'host_stubs.c';stubs.write_text('#include <stdint.h>\nint marlon_covenant_side_ready(void){return 0;}\nint flash_side_executioner_ready(uint32_t i){(void)i;return 0;}\nint marin_side_addition_ready(uint32_t i){(void)i;return 0;}\n')
tasks=[]
for n in ['mg43c_test','mg43c_edit_reset_test','guns_test','field_edit_reset_test','fps_pose_test','animation_route_test','swp_pose_test','category_test','assets_test','verified_fields_test','tick_dispatch_test','support_test','side_only_menu_test']:
 links=[]
 if n in ['mg43c_test','mg43c_edit_reset_test','guns_test','field_edit_reset_test']:links=['native_compat.c','assets.c','tick_dispatch.c',W/'work/secondary-category-20261126/policy_stub.c',W/'work/rearmed-fixes-032/safety_stub.c']
 if n in ['fps_pose_test','swp_pose_test','category_test']:links=['native_compat.c']
 if n=='support_test':links=['native_compat.c','tick_dispatch.c']
 tasks.append(('marlon',n,links))
for name,links in [('assets_test',[]),('guns_test',['native_compat.c','assets.c','tick_dispatch.c']),('category_test',['native_compat.c']),('verified_fields_test',[]),('tick_dispatch_test',[]),('menu_list_test',[]),('company_menu_test',[]),('new_weapons_test',[]),('executioner_test',[]),('executioner_attachment_test',[])]:tasks.append(('flash',name,links))
def fixture(task):
 pack,name,links=task;R=P/pack;source=R/'tests'/(name+'.c');exe=B/(pack+'_'+name+'.exe')
 links=[x if isinstance(x,Path)else R/'src'/x for x in links]
 if '#include "../src/guns.c"'in source.read_text():links.append(stubs)
 q=subprocess.run(list(map(str,c+['-UNDEBUG',source,*links,'-o',exe])),env=env,capture_output=True,text=True);row=dict(pack=pack,test=name,compile=q.returncode,output=q.stdout+q.stderr)
 if not q.returncode:
  case=B/'fixtures'/(pack+'_'+name);case.mkdir(parents=True,exist_ok=True)
  for name_out in re.findall(r'fopen\("([^"]+)"',source.read_text()):(case/name_out).parent.mkdir(parents=True,exist_ok=True)
  q=subprocess.run([str(exe)],capture_output=True,text=True,timeout=60,cwd=case);row.update(exit=q.returncode,result=q.stdout+q.stderr)
 print(pack,name,'PASS'if not row['compile']and not row.get('exit')else'FAIL',flush=True);return row
with concurrent.futures.ThreadPoolExecutor(max_workers=3)as pool:rows=list(pool.map(fixture,tasks))
(B/'manufacturer-tests.json').write_text(json.dumps(rows,indent=2));bad=[r for r in rows if r['compile']or r.get('exit')];assert not bad,json.dumps(bad,indent=2)
# Every generated stat/animation/audio field is byte-identical after removing
# only the explicit side-slot values. This guards packs whose code did not
# otherwise need a feature rewrite or new gameplay regression fixtures.
plan=json.loads((P/'host-plan.json').read_text());parity=[]
def normalize(t):return re.sub(r'(HF_FIELD_AT\(WeaponCustomization,slots,\d+\),HF_U32\()[^)]+(\))',r'\1SIDE_SLOT\2',t)
for pack in ['marin','marlon','royal','freelancer','flash']:
 import re
 source=W/plan['sources'][pack]/'src';dest=P/pack/'src'
 for name in ['generated.h','additions_generated.h','covenant_menu.h']:
  if not(source/name).exists():continue
  assert normalize((source/name).read_text())==normalize((dest/name).read_text()),(pack,name,'non-slot field changed')
  parity.append(dict(pack=pack,file=name,all_non_slot_fields_exact=True))
(B/'field-parity.json').write_text(json.dumps(parity,indent=2));print('MANUFACTURER FIXTURES AND STAT/ANIMATION/AUDIO FIELD PARITY PASS')
