RIFLE + SMG SIDE MODULES — isolated test candidates, 29 November 2026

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
MarinKunzie 0.3.2.03
MarlonBRVP 0.3.2.07
Trios-Royal-Armoury 0.3.2.03
Freelancer-Industries 0.3.2
Flash-Industries 0.3.4
Attachments 0.3.2.17

WEAPONS:
marlon: ARM-95 Muster — existing rails
marin: AR-52 Reclaimer — rail-backed module
marin: BR-14L Magistrate — rail-backed module
marin: SAR-50 Whisperer — rail-backed module
marin: BR-36 Inflictor — rail-backed module
marin: AR-12 Hellhound — rail-backed module
marin: AR-25 Obliterator — rail-backed module
marin: SAR-38 Oppressor — rail-backed module
marin: AR-24MP Liberator — rail-backed module
marin: BR-70 Mandate — rail-backed module
marin: BR-36C Inflictor Carbine — rail-backed module
marin: BR-62H — rail-backed module
marin: JAR-5C — rail-backed module
marlon: AR-29 Pathfinder — rail-backed module
marlon: HAR-12 Sanctioner — existing rails
marlon: AR-70 Quorum — rail-backed module
marlon: AR-46 Accord — rail-backed module
marlon: AR-68 Surrenderer — rail-backed module
marlon: AR-16 Covenant — existing rails
royal: AR-23L Liberator Legacy — rail-backed module
royal: AR-23L/GL Legacy Grenadier — rail-backed module
freelancer: AR-39 Detainment — rail-backed module
freelancer: AR-52B Redline — rail-backed module
flash: AR-15 Justice — existing rails
flash: AR-33 Shredder — rail-backed module
flash: XBR-18 Executioner — rail-backed module
marin: SMG-45 Insinuator — rail-backed module
marin: SMG-45GL Insinuator — rail-backed module
marlon: SWP-45 Reprisal — rail-backed module
marlon: MP-9 Warden — rail-backed module
marlon: MP-9S Warden — rail-backed module
marlon: SMG-84 Lifeline — existing rails
flash: SMG-48 Hunter — rail-backed module
flash: SMG-12 Guard — rail-backed module
