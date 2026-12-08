from pathlib import Path
import json,zipfile,hashlib,sys,subprocess,shutil,re
W=Path.cwd();P=W/'projects/rearmed-rifle-side-rollout-20261129';O=W/'outputs/Rearmed-Rifle-SMG-Side-Modules-Test';O.mkdir(exist_ok=True)
hf=Path('C:/Users/aydan/Documents/hellforgenightly/HellForge');plan=json.loads((P/'host-plan.json').read_text());geometry=json.loads((P/'checks/geometry-proof.json').read_text());assert len(geometry)==34
tests=json.loads((P/'checks/build/attachment-tests.json').read_text());assert all(not x['compile']and x['runs']and all(not t['exit']for t in x['runs'])for x in tests)
manufacturer_tests=json.loads((P/'checks/build/manufacturer-tests.json').read_text());assert len(manufacturer_tests)==23 and all(not x['compile']and not x['exit']for x in manufacturer_tests)
field_parity=json.loads((P/'checks/build/field-parity.json').read_text());assert all(x['all_non_slot_fields_exact']for x in field_parity)
assert json.loads((P/'checks/build/visual-review.json').read_text())['all_34_both_sides_reviewed']
receipt=json.loads((W/'outputs/Safe-Baselines-20261127/backup-receipt.json').read_text())
bases={
 'marin':Path(next(x['backup']for x in receipt['packs']if x['id']=='armscompanies.marinkunzie.rearmed')),
 'royal':Path(next(x['backup']for x in receipt['packs']if x['id']=='armscompanies.trio.rearmed')),
 'marlon':W/'outputs/Rearmed-Muster-Front-Rails-Test/Rearmed-MarlonBRVP-0.3.2.06-Muster-Front-Rails-Test.zip',
 'attachments':W/'outputs/Rearmed-Muster-Front-Rails-Test/Rearmed-Attachments-0.3.2.16-Muster-Front-Rails-Test.zip',
 'freelancer':hf/'mods/Rearmed-Freelancer-Industries-0.3.1-Secondary-Test.zip',
 'flash':hf/'mods/Rearmed-Flash-Industries-0.3.3-Executioner-Attachments-Test.zip'}
versions={'marin':'0.3.2.03','marlon':'0.3.2.07','royal':'0.3.2.03','freelancer':'0.3.2','flash':'0.3.4','attachments':'0.3.2.17'}
labels={'marin':'MarinKunzie','marlon':'MarlonBRVP','royal':'Trios-Royal-Armoury','freelancer':'Freelancer-Industries','flash':'Flash-Industries','attachments':'Attachments'}
readme='''RIFLE + SMG SIDE MODULES — isolated test candidates, 29 November 2026

Use Attachments 0.3.2.17 plus the matching manufacturer candidates for the packs
you normally use. One version of each pack only. All six ZIPs are provided;
absent manufacturers are skipped. Existing Desktop BACKUP ZIPs are untouched.
These candidates have not been installed or tested in-game automatically.

26 assault/battle rifles and eight SMG variants gain side module choices, offering
Nothing, Flashlight and Laser on available sides. Justice's left side is restricted
to Nothing because a fixed side housing obstructs that rail; its right side
offers both modules. Muster, Sanctioner, Covenant and
Justice use their actual existing side rails and the plain modules. Lifeline uses its existing right rail. The other
29 weapons use the modules with the integrated Muster rail. Both original Muster
side selection/save identities and its corrected front mounts are retained.
All eight SMG variants use a single clear mounting side. Both Wardens remain
secondaries with side-only menus; their original fixed attachments are retained.
Hunter also gains only a side menu. Other sidearms, shotguns, sniper rifles,
support weapons and vanilla guns are outside this rollout. SAR-38/SAR-50 and JAR-5C follow the existing rifle registry.

The controller/light inputs/preview/save guard are shared, not one hook set per
gun. Four shared visual entities reuse the same private materials/textures.
Three definition groups contain at most sixteen installed rifles each; eighteen
side choices total. Readiness is checked separately for each installed host.
Stats, audio, reload/ADS/hand bones, original geometry, camo materials, magazines,
GP31, optics, muzzles, secondary policies and F8 assets have been retained.

Offline checks: original rig/geometry/UV/skin/material/clip/GPU parity for every
body; both mounted-side renders reviewed; shared control/preview/persistence and
multi-pack/absent-pack/foreign-host/capacity regression fixtures; strict SDK20
production compile/link; authored ZIP payload/CRC checks and HellForge CLI hashes.
This is not a claim of runtime or multiplayer validation.

In-game check: both sides separately and together, Nothing/removal/replacement,
normal paint/mag/muzzle/optic/GP31 choices, preview, select/back/reopen and game
restart. In a mission check native light controls, laser direction, ADS, partial
and empty reload, firing, dropped gun and picking it up. Per-rifle visual fit and
co-op visibility still need tester confirmation. Shared/coop manifests retained;
do not mix different test builds between co-op players.

PACKS:
'''+''.join(f'{labels[k]} {v}\n'for k,v in versions.items())+'\nWEAPONS:\n'+''.join(f'{h["pack"]}: {h["name"]} — '+('existing rails'if not h['style']else'rail-backed module')+'\n'for h in plan['hosts'])
reports=[]
for slug,base in bases.items():
 stage=P/slug/'build/stage';manifest=json.loads((stage/'hellforge-mod.json').read_text());manifest['version']=versions[slug];manifest['name']=manifest['name'].split(' (')[0]+' (Rifle + SMG Side Modules Test)';manifest['description']='Isolated shared left/right laser and flashlight rollout on 26 rifles and eight SMG variants; existing rails used where present, rail-backed modules elsewhere. Matching manufacturer/attachments candidates required.'
 (stage/'hellforge-mod.json').write_text(json.dumps(manifest,indent=2))
 dll='rearmed_attachments.dll'if slug=='attachments'else('marin_guns.dll'if slug=='marin'else slug+'_guns.dll')
 if slug!='attachments':assert b'rearmed_side_host_ready_v1\0'in(stage/dll).read_bytes()
 with zipfile.ZipFile(base)as z:
  assert z.testzip()is None;prefix=next(n[:-len('hellforge-mod.json')]for n in z.namelist()if n.endswith('hellforge-mod.json'))
  original={n[len(prefix):]:z.read(n)for n in z.namelist()if not n.endswith('/')and n.startswith(prefix)}
 # Keep the packaged baseline file list: materialized stage caches/literals
 # are build inputs, not additional distributable data.
 rows=dict(original);rows[dll]=(stage/dll).read_bytes();rows['hellforge-mod.json']=(stage/'hellforge-mod.json').read_bytes()
 for name in original:
  if not name.startswith('data/'):continue
  p=stage/name
  if p.exists()and p.read_bytes()!=original[name]:
   assert slug=='attachments'and name.startswith('data/4f9d32adec64bac5.patch_0'),(slug,name,'unexpected baseline asset edit')
   rows[name]=p.read_bytes()
 # Newly appended native rig overrides: no baseline body archive is edited.
 for p in (stage/'data').iterdir():
  name='data/'+p.name
  if name in original or not p.is_file():continue
  # The new overlays are the only authored stage additions since the copy.
  source=W/plan['sources'][slug]/'build/stage/data'/p.name
  if not source.exists():rows[name]=p.read_bytes()
 rows['README-RIFLE-SMG-SIDE-MODULES-TEST.txt']=readme.encode('utf-8')
 target=O/f'Rearmed-{labels[slug]}-{versions[slug]}-Rifle-SMG-Side-Modules-Test.zip'
 with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for name,b in sorted(rows.items()):z.writestr(name,b)
 with zipfile.ZipFile(target)as z:
  assert z.testzip()is None and len(z.namelist())==len(set(z.namelist()))
  for name,b in rows.items():assert z.read(name)==b
 cli=hf/'app/cli/HellForge.Cli.exe';q=subprocess.run([str(cli),'mod-hash','--mod',str(target)],capture_output=True,text=True,timeout=180);assert not q.returncode,q.stdout+q.stderr;identity=json.loads(q.stdout);assert identity['version']==versions[slug]
 report=dict(pack=slug,version=versions[slug],file=str(target),bytes=target.stat().st_size,sha256=hashlib.sha256(target.read_bytes()).hexdigest(),mod_hash=identity,baseline=str(base),changed=[n for n in original if original[n]!=rows.get(n)],added=sorted(set(rows)-set(original)),runtime_verified=False)
 reports.append(report);(P/slug/'STATUS.json').write_text(json.dumps(report,indent=2));print('PACKAGED',slug,target.name,flush=True)
(O/'README.txt').write_text(readme,encoding='utf-8');(O/'BUILD-VERIFICATION.json').write_text(json.dumps(dict(packs=reports,shared_tests=tests,manufacturer_tests=manufacturer_tests,field_parity=field_parity,geometry=geometry,baseline_files_preserved=True,runtime_verified=False),indent=2))
shutil.copy2(P/'host-plan.json',O/'RIFLE-MOUNT-LIST.json')
(P/'STATUS.json').write_text(json.dumps(dict(stage='34-weapon rifle/SMG side-module candidates packaged; in-game fit/save/controls/co-op pending',packs=reports),indent=2))
(P/'AGENTS.md').write_text('''# Rifle side rollout —29 November2026
Isolated test candidates. Do not overwrite source baselines or installed mods.
34 rifle/SMG hosts: five existing-rail models,29rail-backed; SMGs single-side. Shared
controller in Attachments, four shared model entities. Three fixed catalogue
groups <=16installed hosts;18choices, per-host readiness. Original Muster group
and model/save keys stable. No new per-weapon hooks, no stats/audio/camo edits. Wardens and Hunter use
rearmed_side_defaults_v1 to seed only two private Nothing records before shared
side choices publish; SDK-owned mastery links remain. Without optional provider,
Wardens/Hunter retain original fixed menus. Secondary policies unchanged.
Five manufacturers export rearmed_side_host_ready_v1, original verified setup
gates publication. Side slots6/9 appended to original lists, native save/type
read-only view preserved. Preserve exact native node hashes23569738/ff60dc32,
caller/volatile-register bridges, forced preview refresh and foreign forwarding.
Reclaimer borrowed builder mask now permits added6/9; menu caches invalidated
when a host publishes. All originals and BACKUPs untouched. Geometry original
node/UV/skin/material/clip/GPU checks and both render views verified perhost.
Build/test reports under checks/build. Outputs/Rearmed-Rifle-Side-Modules-Test.
Justice left Nothing-only: fixed housing blocks the rail; right fully enabled.
Do not claim runtime/co-op validation; no new candidates installed yet.
Generation scripts are ONE-SHOT; restore fresh source copies before rerunning.
''')
print('ALL SIX CANDIDATES VERIFIED')
