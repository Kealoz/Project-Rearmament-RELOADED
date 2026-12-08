from pathlib import Path
import json,hashlib,zipfile,subprocess,re
W=Path.cwd();P=W/'projects/rearmed-side-followup-20261129';OLD=W/'projects/rearmed-rifle-side-rollout-20261129';O=W/'outputs/Rearmed-Side-UI-Mount-Fixes-Test';O.mkdir(exist_ok=True);hf=Path('C:/Users/aydan/Documents/hellforgenightly/HellForge');prior=json.loads((W/'outputs/Rearmed-Rifle-SMG-Side-Modules-Test/BUILD-VERIFICATION.json').read_text());tests=json.loads((P/'checks/build/attachment-tests.json').read_text());assert all(not t['compile']and t['runs']and all(not r['exit']for r in t['runs'])for t in tests)
mounts=json.loads((P/'checks/mounts/proof.json').read_text());duplicates=json.loads((P/'checks/duplicate-model-fix.json').read_text());assert len(mounts)==4 and len(duplicates)==2
versions={'attachments':'0.3.2.18','marin':'0.3.2.04','marlon':'0.3.2.08'};labels={'attachments':'Attachments','marin':'MarinKunzie','marlon':'MarlonBRVP'}
notes='''SIDE UI / MODEL MOUNT FIXES — 29 November 2026

Replace only these three packs; one version of each enabled:
Attachments 0.3.2.18, MarinKunzie 0.3.2.04, MarlonBRVP 0.3.2.08.
Keep the matching Royal 0.3.2.03 side-module test if you use it.

Changes:
- Native Paint lists are kept separate from attachment lists. Rail controls
  no longer remap the Pattern category or appear on the Paint panel.
- Returning to Attachments rebuilds its native cards after using a rail page.
- BR-14L and BR-70 duplicate model copies gain the missing two side nodes.
  BR-14L live preview was captured using its older 37-node model despite a
  selected side module; the duplicate package was still supplying that copy.
  Each copy keeps its own original rig/geometry/material/physics references.
- BR-36 and BR-36C side mounts lowered 25mm onto the flat side.
- Pathfinder side mounts moved back 25mm and down 15mm from the previous test.
- SWP-45 side mount lowered 70mm from the previous test to clear the handle.

No manufacturer DLL, stats, reload routing, original animation bones, clips,
materials or GPU geometry changed in this follow-up. AR-16 reload and MG-43C
first-person reports remain under investigation; file parity does not prove
that their in-game animation routing is correct.

Offline: strict SDK20 compiler; all16 shared controller tests passed, including
Paint/Attachments switching without replacing either panel's selection;
original geometry/GPU/rig checks and archive readback; ZIP CRC/hash checks.
Not yet confirmed in-game or co-op.

Test Paint -> left/right rail -> Paint -> Attachments using both keyboard
and mouse. Check BR-14L/BR-70 side previews, both BR-36s, Pathfinder, and SWP-45
handle clearance. Check select/back/reopen and restart retention.
'''
reports=[]
for slug,version in versions.items():
 entry=next(x for x in prior['packs']if x['pack']==slug);base=Path(entry['file']);base=base if base.exists()else hf/'mods'/base.name;assert hashlib.sha256(base.read_bytes()).hexdigest()==entry['sha256']
 with zipfile.ZipFile(base)as z:rows={n:z.read(n)for n in z.namelist()if not n.endswith('/')}
 original=dict(rows);stage=P/slug/'build/stage';manifest=json.loads(rows['hellforge-mod.json']);manifest['version']=version;manifest['name']=manifest['name'].split(' (')[0]+' (Side UI and Mount Fixes Test)';manifest['description']='Isolated side-module Paint UI, duplicate model-node and mounting corrections. Matching side rollout candidates required.';rows['hellforge-mod.json']=json.dumps(manifest,indent=2).encode();(stage/'hellforge-mod.json').write_bytes(rows['hellforge-mod.json'])
 if slug=='attachments':rows['rearmed_attachments.dll']=(stage/'rearmed_attachments.dll').read_bytes()
 else:
  # Manufacturer logic is unchanged: retain the exact existing DLL.
  dll='marin_guns.dll'if slug=='marin'else'marlon_guns.dll';assert rows[dll]==(OLD/slug/'build/stage'/dll).read_bytes()
  for f in(stage/'data').iterdir():rows['data/'+f.name]=f.read_bytes()
 rows['README-RIFLE-SMG-SIDE-MODULES-TEST.txt']=notes.encode()
 changes=[n for n in original if rows[n]!=original[n]];added=sorted(set(rows)-set(original));allowed={'hellforge-mod.json','README-RIFLE-SMG-SIDE-MODULES-TEST.txt','rearmed_attachments.dll'}|{'data/'+f.name for f in(stage/'data').iterdir()}if(stage/'data').exists()else {'hellforge-mod.json','README-RIFLE-SMG-SIDE-MODULES-TEST.txt','rearmed_attachments.dll'};assert set(changes+added)<=allowed
 target=O/f'Rearmed-{labels[slug]}-{version}-Side-UI-Mount-Fixes-Test.zip'
 with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for n,b in sorted(rows.items()):z.writestr(n,b)
 with zipfile.ZipFile(target)as z:
  assert z.testzip()is None and len(z.namelist())==len(set(z.namelist()))
  for n,b in rows.items():assert z.read(n)==b
 q=subprocess.run([str(hf/'app/cli/HellForge.Cli.exe'),'mod-hash','--mod',str(target)],capture_output=True,text=True,timeout=180);assert not q.returncode,q.stdout+q.stderr;identity=json.loads(q.stdout);assert identity['version']==version
 reports.append(dict(pack=slug,version=version,file=str(target),bytes=target.stat().st_size,sha256=hashlib.sha256(target.read_bytes()).hexdigest(),mod_hash=identity,baseline=str(base),changed=changes,added=added,runtime_verified=False));print('PACKAGED',target.name,flush=True)
(O/'README.txt').write_text(notes);(O/'BUILD-VERIFICATION.json').write_text(json.dumps(dict(packs=reports,tests=tests,mounts=mounts,duplicates=duplicates,runtime_verified=False),indent=2));(P/'STATUS.json').write_text(json.dumps(dict(stage='UI/model mount candidates packaged; animation investigation remains open',packs=reports),indent=2))
