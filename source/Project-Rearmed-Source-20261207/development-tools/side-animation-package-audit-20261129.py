from pathlib import Path
import json,zipfile,hashlib,re,sys,struct
W=Path.cwd();P=W/'projects/rearmed-rifle-side-rollout-20261129';O=P/'checks/animation-audit';O.mkdir(exist_ok=True)
report=json.loads((W/'outputs/Rearmed-Rifle-SMG-Side-Modules-Test/BUILD-VERIFICATION.json').read_text());plan=json.loads((P/'host-plan.json').read_text())
sys.path.insert(0,str(W/'projects/rearmed-clean/tools'));from sdk_hash import resource_hash as H
rows=[]
for pack in report['packs']:
 current=Path(pack['file']);current=current if current.exists()else Path('C:/Users/aydan/Documents/hellforgenightly/HellForge/mods')/current.name
 assert hashlib.sha256(current.read_bytes()).hexdigest()==pack['sha256'],(pack['pack'],'candidate changed since packaging')
 with zipfile.ZipFile(current)as new:
  baseline=Path(pack['baseline'])
  if baseline.exists():
   with zipfile.ZipFile(baseline)as old:
    oldnames=[n for n in old.namelist()if not n.endswith('/')];prefix=next(n[:-len('hellforge-mod.json')]for n in oldnames if n.endswith('hellforge-mod.json'));original={n[len(prefix):]:old.read(n)for n in oldnames}
   evidence='original ZIP'
  else:
   stage=W/plan['sources'][pack['pack']]/'build/stage'
   original={n:(stage/n).read_bytes()for n in new.namelist()if not n.endswith('/')and n not in pack['added']and(stage/n).exists()}
   evidence='preserved pre-rollout source stage; old import ZIP removed by launcher'
  changed=[rel for rel,b in original.items()if b!=new.read(rel)]
  assert sorted(changed)==sorted(pack['changed']),(pack['pack'],changed,pack['changed'])
  added_archives=[]
  for rel in pack['added']:
   if not re.fullmatch(r'data/[0-9a-f]{16}\.patch_\d+',rel):continue
   b=new.read(rel);nt,n=struct.unpack_from('<II',b,4);a=72+nt*32;entries=[struct.unpack_from('<QQ',b,a+i*80)for i in range(n)]
   assert all(typ==H('unit')for key,typ in entries),(pack['pack'],rel,'non-unit resource added')
   added_archives.append(dict(archive=rel,resources=[f'{key:016x}'for key,typ in entries],types=['unit']))
  assert not any('animation' in name.lower()or 'state_machine'in name.lower()or 'bones'in name.lower()for name in changed)
 rows.append(dict(pack=pack['pack'],baseline_evidence=evidence,all_preexisting_data_recipes_and_asset_files_exact_except_owned_module_library=all(n.startswith('data/4f9d32adec64bac5.patch_0')for n in changed if n.startswith('data/')),changed=changed,added_archive_resources=added_archives))
source=[]
for pack,root in plan['sources'].items():
 if pack=='attachments':continue
 before=W/root/'src';after=P/pack/'src';facts=[]
 for f in before.iterdir():
  if not f.is_file():continue
  if any(x in f.name.lower()for x in ['animation','native_compat','reload','mg43c','support','legacy_visuals']):
   same=f.read_bytes()==(after/f.name).read_bytes();facts.append(dict(file=f.name,byte_identical=same));assert same,(pack,f.name)
 def normalized(t):return re.sub(r'(HF_FIELD_AT\(WeaponCustomization,slots,\d+\),HF_U32\()[^)]+(\))',r'\1SIDE_SLOT\2',t)
 for name in ['generated.h','generated_mg43c.h','additions_generated.h']:
  if(before/name).exists():assert normalized((before/name).read_text())==normalized((after/name).read_text()),(pack,name)
 source.append(dict(pack=pack,animation_code=facts,all_generated_non_slot_fields_exact=True))
result=dict(packages=rows,source=source,all_existing_animation_assets_and_state_machines_unchanged=True,all_declared_reload_and_handling_fields_unchanged=True,runtime_animation_behavior_not_proven_by_file_parity=True)
(O/'package-animation-audit.json').write_text(json.dumps(result,indent=2));print(json.dumps(dict(packs=len(rows),all_existing_animation_assets_and_state_machines_unchanged=True,all_declared_reload_and_handling_fields_unchanged=True)))
