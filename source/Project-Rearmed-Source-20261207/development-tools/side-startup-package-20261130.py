from pathlib import Path
import json,zipfile,hashlib
p=Path('projects/rearmed-side-startup-retry-20261130');stage=p/'attachments/build/stage';f=stage/'hellforge-mod.json';m=json.loads(f.read_text());m.update(name='Arms Companies - Attachments - Rearmed (Startup Retry Test)',version='0.3.2.22',description='Waits for the validated engine node API before installing side-module hooks. Bounded retry; preserves equipped rails, paints, hand poses and all assets from 0.3.2.21.');f.write_text(json.dumps(m,indent=2)+'\n')
(stage/'README-STARTUP-RETRY-TEST.txt').write_text('''SIDE MODULE STARTUP RETRY TEST 0.3.2.22

Confirmed failure: session 4d2e945d561b492ca939c06e69fcf673 attempted side-module bridge setup with both UnitHasNode/UnitNode table entries unavailable. Setup ran only once and could never recover; choices remained withheld until timeout.

This candidate checks those exact engine pointers and native code witnesses before installing any side-module hooks. Missing tables are polled on the existing game-thread dispatcher every 250 ms for up to 90 seconds. Setup installs once when ready. Incompatible code, timeout or a refused hook chain fails closed and is never replayed. Entity readiness and engine readiness may arrive in either order.

All 21 regression tests passed. Every model, material, texture, animation, ID, stat and existing data asset is byte-identical to 0.3.2.21. Retains equipped accessory component-1 repair and paint/grip fixes. Live startup and equipped visual testing remain required. This does not claim to fix the separate intermittent ship_intro loading stall.
''')
base=Path('outputs/Rearmed-Attachments-Equipped-Rails-Test/Rearmed-Attachments-0.3.2.21-Equipped-Rails-Test.zip');changes=[]
with zipfile.ZipFile(base)as z:
 for i in z.infolist():
  if not i.is_dir()and(stage/i.filename).read_bytes()!=z.read(i.filename):changes.append(i.filename)
assert set(changes)=={'hellforge-mod.json','rearmed_attachments.dll'},changes
out=Path('outputs/Rearmed-Attachments-Startup-Retry-Test');out.mkdir(exist_ok=True);dest=out/'Rearmed-Attachments-0.3.2.22-Startup-Retry-Test.zip'
with zipfile.ZipFile(dest,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
 for f in sorted(stage.rglob('*')):
  if f.is_file():z.write(f,f.relative_to(stage).as_posix())
proof=dict(version='0.3.2.22',changed_existing_files=changes,new_files=['README-STARTUP-RETRY-TEST.txt'],tests=21,assets_identical=True,sha256=hashlib.sha256(dest.read_bytes()).hexdigest())
(p/'checks/package-proof.json').write_text(json.dumps(proof,indent=2));print(dest.resolve());print(json.dumps(proof,indent=2))
