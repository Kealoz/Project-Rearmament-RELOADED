from pathlib import Path
import json,hashlib
W=Path.cwd(); P=W/'projects/rearmed-side-modules-20261127'; C=P/'checks'
saved=json.loads((C/'muster-native-save-after-restart.json').read_text(encoding='utf-8-sig'))
assert saved['mixId32']==0x34d3d6e1
slots=saved['customizations'][0]['slots']
assert slots[5]==0xcc0552fe and slots[7]==0x03218fc4
proof=dict(native_save=True,profile_files_manually_modified=False,left=dict(item='cc0552fe',kind='laser',saved_position=5),right=dict(item='03218fc4',kind='flashlight',saved_position=7),prior_session='8602613f3fb24ba89aedb0297ab7989b',restart_session='62191a047a8a47e3b8b80ae68412d2a1',reopened_menu_pending=True)
(C/'persistence-proof-20261128.json').write_text(json.dumps(proof,indent=2))
status=json.loads((P/'STATUS.json').read_text()); status.update(stage='Muster pilot: both native preview children verified; native save survives restart; reopened menu/runtime checks pending',run=proof['restart_session'],previewVerified=True,nativeSavedPairVerified=True)
status['pending']=['Reopened menu after restart','Native light controls','Mission reload/ADS/fire/drop','Other host rollout','External co-op validation']
if proof['restart_session'] not in status['sessions']:status['sessions'].append(proof['restart_session'])
(P/'STATUS.json').write_text(json.dumps(status,indent=2))
print('Verified native saved pair; checkpoint written')
