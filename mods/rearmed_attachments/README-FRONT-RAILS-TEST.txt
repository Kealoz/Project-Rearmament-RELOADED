Muster original front-side rails correction —29November2026

Use this matching pair together: Marlon0.3.2.06 + Attachments0.3.2.16.
Replace only the previous Marlon0.3.2.05/Attachments0.3.2.15 pilot pair.
Leave Flash, Marin, Royal and other mods as they are; one version per pack.

Muster already has left and right rails at the front. This corrects the earlier
pilot's added-rail placement: both mounts move onto those existing rail faces,
and the laser/flashlight now use their plain native geometry with no extra rail.
The two side slot/item/model identities remain stable, preserving saved choices.

Gun geometry, textures/camos, original37rig nodes, reload/ADS/hand targets, stats,
existing attachments, all controller code and both DLLs are byte-identical to
the working pilot. Only the two added mount positions and two module visuals
change, plus manifest version/description and these instructions.

Checked: both rail meshes measured; both rendered side views reviewed; original
rig/geometry/skin/UV/materials and body GPU preserved; plain module geometry,
emitters and all nodes match native; resource readback, exact installed baseline
parity, ZIPCRC/everyfile and actual CLI mod hashes. Code/tests were not changed;
the prior27-suite result remains historical, not a new gameplay verification.

Test both sides/each module, removal/replacement, save/restart, real mission
laser/light controls, ADS, partial/empty reload, firing, dropped gun, GP31/optic/
camo compatibility. Visual placement and mission/co-op still require in-game
confirmation. Desktop BACKUPs remain untouched. No install or profile edits made.
