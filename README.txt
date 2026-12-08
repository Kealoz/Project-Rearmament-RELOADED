Project Rearmed (Arms Companies Rearmed), handoff of 2026-12-07
Credit: Trio / Project Rearmed. Built for HellForge 0.5.0-beta (SDK 20), game build 25480438.

mods/      The installed mods, as they run now. Copy each folder into HellForge's mods folder.
           rearmed_marinkunzie 0.3.2.07, rearmed_marlon 0.3.2.10, rearmed_royal 0.3.2.04,
           rearmed_flash 0.3.5, rearmed_freelancer 0.3.3, rearmed_attachments 0.3.2.24,
           armscompanies_armoury_overhaul 1.0.1, catalogue_startup_gate 0.1.0,
           Science Division 0.1.19 (zip, loaded as is; no source exists for it).
source/Project-Rearmed-Source-20261207/
           Source of the six packs and the UI overhaul, with all our changes. Build:
             python -I tools/build.py --hellforge <HellForge folder> --tests
           (output goes to .build/, left out of this zip).
source/catalogue-startup-gate/
           Source of the catalogue startup gate.
CURRENT-STATE.md
           Change log of what was changed and why. Paths in it refer to the original
           working folder; the handover material it mentions is not included here.

Not yet tested in game: the grown-table fix (all packs), F8 trait editing in all packs,
and the Hold-R flashlight crash fix (Attachments 0.3.2.24).
