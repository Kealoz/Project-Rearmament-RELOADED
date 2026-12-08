Rearmed Freelancer-Industries 0.3.1 — persistent secondary category test

Replace the older Freelancer-Industries pack only; use one version per pack.
For this test install BOTH Marlon and Freelancer candidates from this folder.
Keep Armoury Restored enabled and the other accepted packs unchanged.
Requires HellForge0.5 / SDK20 / game25480438.

Fixes the stale armoury classification of MP-9, MP-9S and SG-26 Breacher:
each owning pack reapplies its exact private secondary loadout policy before
the SDK builds the armoury list. Initial cache repair is independent of
equipment/model/optional-menu verification. It uses the existing SDK game-thread
callback during bounded startup only; later F8/reload/other-mod list rebuilds
are protected by a chained SDK BuildArmoryList hook. No cached lists are patched,
no global categories are replaced, and no vanilla/foreign weapons are changed.

Existing stats, models, rigs, animations, paint fixes, attachment options,
HUD/F8 resources, saved IDs, category policy for all other guns and no-pickup
equipment code remain byte-identical. The other readiness checks may still
report independent Armoury Restored compatibility problems; this specifically
removes their ability to block the secondary-tab repair.

Test with Armoury Restored: confirm all three in Secondary, change an ordinary
weapon stat in F8 and apply it, reopen the armoury, then close/relaunch and
confirm all three remain in Secondary. Check both Wardens and Breacher, plus
an ordinary primary remains Primary. Retain logs if anything moves back.

Offline: two fresh-process integration runs load both real policy DLLs and
their actual private category setters; captured stale cache,100F8-like
rebuilds, armoury object replacement, entity reload, stalled equipment,
idle no-polling, hook retry and native/shared record rejection pass.
20 existing content/editor/menu fixtures and both strict production builds
pass. Existing runtime assets are byte-identical; every ZIP payload/hash is
checked. Actual in-game restart/F8 validation remains pending.
