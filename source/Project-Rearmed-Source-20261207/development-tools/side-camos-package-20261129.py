from pathlib import Path
import json,zipfile,hashlib
P=Path('projects/rearmed-side-camos-20261129');stage=P/'attachments/build/stage'
f=stage/'hellforge-mod.json';m=json.loads(f.read_text());m.update(name='Arms Companies - Attachments - Rearmed (Side Module Camo Test)',version='0.3.2.20',description='Side laser and flashlight paint inheritance for preview and equipped units. Preserves 0.3.2.19 grip poses and all models, attachments and saved identities.');f.write_text(json.dumps(m,indent=2)+'\n')
readme='''SIDE MODULE CAMO TEST 0.3.2.20
Replaces Attachments 0.3.2.19 only. Keep manufacturer packs unchanged.

Changes: temporary native preview paint entries and per-unit equipped-module paint inheritance. Both plain modules on existing rifle rails and rail-backed modules are covered. Lenses and emitters are excluded. Default paint resets original textures. No meshes, textures, animation assets, emitter locations, stats, attachment identities or save formats changed.

Check AR-70 Quorum first: select side flashlight and laser, change Default/Helldiver/another unlocked paint, back out and equip it. Compare preview and mission. Check lights and lasers still function. Then check a rifle using existing rails such as Muster.

Known separate issue: added rails visible in preview but absent equipped is not declared fixed by this build. Quorum log confirms the expected rail-backed entity is spawned; UnitComponentData references also match. No speculative geometry or visibility edits included.

Validation: strict SDK20 build and 19 automated checks passed, including native forwarding, exact Quorum host ownership, stale-child exclusion, default reset, native magazine paint preservation and preview capacity rollback. In-game and co-op verification pending. No installed mod or Desktop backup overwritten.
'''
(stage/'README-SIDE-CAMO-TEST.txt').write_text(readme)
base=Path('outputs/Rearmed-Attachments-Grip-Hand-Poses-Test/Rearmed-Attachments-0.3.2.19-Grip-Hand-Poses-Test.zip')
changes=[]
with zipfile.ZipFile(base)as z:
 for i in z.infolist():
  if not i.is_dir() and (stage/i.filename).read_bytes()!=z.read(i.filename):changes.append(i.filename)
assert set(changes)=={'hellforge-mod.json','rearmed_attachments.dll'},changes
O=Path('outputs/Rearmed-Attachments-Side-Camo-Test');O.mkdir(exist_ok=True)
out=O/'Rearmed-Attachments-0.3.2.20-Side-Camo-Test.zip'
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
 for f in sorted(stage.rglob('*')):
  if f.is_file():z.write(f,f.relative_to(stage).as_posix())
proof=dict(version='0.3.2.20',changed_existing_files=changes,assets_identical_to_019=True,tests=19,in_game_verified=False,rail_visibility_fixed=False,sha256=hashlib.sha256(out.read_bytes()).hexdigest(),bytes=out.stat().st_size)
(P/'checks/package-proof.json').write_text(json.dumps(proof,indent=2));(O/'README.txt').write_text(readme)
print(out.resolve());print(json.dumps(proof))
