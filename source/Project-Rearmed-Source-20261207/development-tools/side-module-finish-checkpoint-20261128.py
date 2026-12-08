from pathlib import Path
import json,hashlib,zipfile
W=Path.cwd(); P=W/'projects/rearmed-side-modules-20261127'; C=P/'checks'; O=W/'outputs/Rearmed-Side-Modules-Muster-Test'
live=json.loads((C/'both-sides-live-proof.json').read_text())
assert live['pid']==22388 and live['base_entity']=='0x34d3d6e1cecf1bdd'
assert live['left_child'] and live['right_child']
assert '0x408110a33ee0c9c4' in live['config_keys'] and '0x622568df867c4607' in live['config_keys']
proof=json.loads((C/'persistence-proof-20261128.json').read_text())
proof.update(restart_session='8eefd14ee2b7413681499d73ae2b64c8',reopened_menu_pending=False,reopened_native_preview=live,left_menu_selected='Laser',right_menu_selected='Flashlight',shared_hook_compatibility_fix_verified=True)
(C/'persistence-proof-20261128.json').write_text(json.dumps(proof,indent=2))
status=json.loads((P/'STATUS.json').read_text())
status.update(stage='Muster pilot packaged and installed; native preview replacement/removal, paired selection and restart persistence verified; mission checks remain',run=proof['restart_session'],nativeSavedPairVerified=True,temporaryHelper='Removed local.rearmed.side-test-driver after clean session stop; no test harness is included in candidate ZIPs.',gameState='Closed cleanly after verification')
status['pending']=['Real weapon native light controls','Mission reload/ADS/fire/drop','Other host rollout after pilot mission verification','External co-op validation']
if proof['restart_session'] not in status['sessions']:status['sessions'].append(proof['restart_session'])
(P/'STATUS.json').write_text(json.dumps(status,indent=2))
for row in json.loads((O/'package-proof.json').read_text()):
    candidates=list(O.glob('*'+row['sha256']+'*')) if False else list(O.glob('Rearmed-'+('Attachments' if row['pack']=='attachments' else 'MarlonBRVP')+'-*.zip'))
    assert len(candidates)==1
    zpath=candidates[0]; assert hashlib.sha256(zpath.read_bytes()).hexdigest()==row['sha256']
    with zipfile.ZipFile(zpath) as z:assert z.testzip() is None and not any('driver' in n.lower() for n in z.namelist())
readme='''MUSTER SIDE MODULE PILOT — 28 NOVEMBER 2026

Installed pair: Marlon0.3.2.05 + Attachments0.3.2.15. Marin and Royal remain on the safe baseline versions. The four Desktop BACKUP ZIPs are untouched.

Only ARM-95 Muster gains Left Rail and Right Rail choices: Nothing, Flashlight, Laser. Existing stats, original model geometry, original rig nodes, animations and GPU bytes are preserved. Two receiver-owned mounting joints are appended. Other weapons have no side modules enabled yet.

Verified in the native armoury: model appearance, replacement/removal, independent left/right selection, laser + flashlight together, native Save, clean restart, reopening with both original saved choices and both child models restored. All27 automated suites and strict SDK20 DLL builds passed. The temporary armoury-opening harness has been removed.

NEXT REQUIRED TEST: Equip Muster normally, enter a mission, verify the side laser/light and native light controls, ADS, fire, partial/empty reloads, drop/pickup and existing GP31/optic/camo behavior. Actual equipped weapon behavior has NOT been verified by the menu-only automation. Co-op needs a tester. Keep this pair labelled as a pilot; it is not the broad four-pack rollout or a new safe baseline.

Shared-hook restart defect fixed: the old validation guard checked an immediate caller address, which changes when Trailblazer forwards the shared function. Exact Muster identity now gates a read-only type view instead; unrelated weapons and original rows are untouched.

Use both matching ZIPs together. Future rifles with existing physical side rails will use direct modules; suitable bare sides may use the reusable rail-backed module. No duplicate rails will be stacked onto existing ones.
'''
(O/'README.txt').write_text(readme,encoding='utf-8')
with (P/'AGENTS.md').open('a') as f:f.write('\nFinal checkpoint28Nov: fixed retry8eefd14ee2b7413681499d73ae2b64c8 PASSED reopened native menu: Left Laser/Right Flashlight selected; preview children2662/2663 and exact six keys. checks/persistence-proof-20261128.json has evidence. Clean CLI stop succeeded; temporary helper removed. Pilot pair remains installed. Mission checks and broad rollout pending; do not claim equipped/co-op verification.\n')
print('Pilot checkpoint, persistence evidence and archive checks complete')
