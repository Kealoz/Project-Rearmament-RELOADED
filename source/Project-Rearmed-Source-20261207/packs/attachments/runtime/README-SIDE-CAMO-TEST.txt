SIDE MODULE CAMO TEST 0.3.2.20
Replaces Attachments 0.3.2.19 only. Keep manufacturer packs unchanged.

Changes: temporary native preview paint entries and per-unit equipped-module paint inheritance. Both plain modules on existing rifle rails and rail-backed modules are covered. Lenses and emitters are excluded. Default paint resets original textures. No meshes, textures, animation assets, emitter locations, stats, attachment identities or save formats changed.

Check AR-70 Quorum first: select side flashlight and laser, change Default/Helldiver/another unlocked paint, back out and equip it. Compare preview and mission. Check lights and lasers still function. Then check a rifle using existing rails such as Muster.

Known separate issue: added rails visible in preview but absent equipped is not declared fixed by this build. Quorum log confirms the expected rail-backed entity is spawned; UnitComponentData references also match. No speculative geometry or visibility edits included.

Validation: strict SDK20 build and 19 automated checks passed, including native forwarding, exact Quorum host ownership, stale-child exclusion, default reset, native magazine paint preservation and preview capacity rollback. In-game and co-op verification pending. No installed mod or Desktop backup overwritten.
