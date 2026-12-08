Flash Industries0.3.3 — Executioner attachments test

Replace Flash0.3.2 only; enable one version per pack. Other packs stay unchanged.
User confirmed0.3.2stock camo. All model/rig/geometry/texture/physics archives,
weapon stats/audio/reload, HUD/F8icons and existing eight guns remain unchanged.

Executioner now offers its compatible Adjudicator customization:
-2x/4x/10x optics.
-Compensator, Flash Hider and the supplied custom Muzzle Brake.
-Angled grip, angled grip/laser, laser/light module, vertical grip and grip/light.
-Existing native paints, including working stock paint routing.

Eleven private SDKattachment definitions are restricted to Executioner;32private
F8attachment modifier fields have guarded read/edit/reset adapters. The original
weapon editor fields remain; nine total weapon pages contain702private fields.
The existing magazine is retained. No magazine-choice expansion is included.
Its top rail was already clear; earlier fixed-optic assumption was incorrect.
Native donor optics/defaults are restored, with no geometry cut or mount offset.

Offline verification:10fixture suites, five-host borrowed-menu isolation and
admission failure checks, all32private attachment field edits/reset/rollback,
strictSDK20DLL, native editor parser, old fields and full asset byte parity,
ZIPCRC/everypayload and CLI mod hash. These are not in-game/co-op confirmations.

Test: open Customize, fit each optic/muzzle/underbarrel, remove/change each,
check fit/ADS and hand position, preserve paint, save and restart. Check F8
attachment penalties and reset. Confirm partial/empty reload and audio, then
mission/co-op separately. Keep0.3.2as rollback. Optional attachment pack support
uses the standard host registry; shared custom launcher rollout is not certified
by this test and its pack has not been modified.
