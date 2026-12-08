# Project Rearmed: local checkpoint

Confidential handover material: do not publish or upload (see handover/CONFIDENTIAL-NOTICE.txt).

## 2026-12-05: installed builds
Machine: HellForge 0.5.0-beta (commit 806685d8), SDK 20, game build 25480438.

| Mod id | Version | Baseline zip (now in originals/) |
|---|---|---|
| armscompanies.marinkunzie.rearmed | 0.3.2.02 | BACKUP MarinKunzie 0.3.2.02.zip |
| armscompanies.marlon.rearmed | 0.3.2.04 | BACKUP MarlonBRVP 0.3.2.04.zip |
| armscompanies.trio.rearmed | 0.3.2.02 | BACKUP Trios Royal Armoury 0.3.2.02.zip |
| armscompanies.zz-attachments.rearmed | 0.3.2.14 | BACKUP Attachments 0.3.2.14.zip |

These are the handover's "safe baselines" (handover/handover/CURRENT-STATE.md). The Muster pilot pair (Marlon 0.3.2.05 + Attachments 0.3.2.15) was not supplied as installable zips. Its source is in `source/Project-Rearmed-Source/experiments/muster-*`. Muster Marlon's data spec is byte-identical to 0.3.2.04's. Muster Attachments' spec adds one session package of two rail units, which the data specs already reference. So it looks rebuildable here; not tried yet. Recorded hashes of the tested zips: Marlon d8621a91..., Attachments 8000c920....

Checks done here:
- `HellForge.Cli mods`: all four are listed, enabled, and none is marked unsupported.
- `build-data --install`: all four data specs built.
- Not yet tested in game (neither as zips nor as folders).

Working copies: the four zips are unpacked as folders `mods/rearmed_marinkunzie`, `rearmed_marlon`, `rearmed_royal`, `rearmed_attachments` (Marin's game-content files rebuilt with `assets-rebuild`). `mod-hash` of each folder equals its zip's: Marin 06667bd1, Marlon 7908288c, Royal e7bedc6a, Attachments 132e2491. Never put a zip back in mods/ beside its folder (same id: neither loads). Code changes go in `source/Project-Rearmed-Source/packs/<pack>/src`; the built DLL is copied into the mod folder; release zips come from `HellForge.Cli package-mod`. Launcher copies of the baseline zips moved to `mod-backups/rearmed-baseline-unpacked-20261205/`.

Git: this folder is a local repo (`originals/` ignored, core.autocrlf false); baseline commit 089dd0c.

Rollback: the original 0.3.2 zips and their unpacked folders are in `mod-backups/rearmed-0.3.2-original-20261205/`.

Not installed: Catalogue Startup Gate 0.1.0 (experimental). Its zip is in `originals/` and extracted to `catalogue-startup-gate/`.

## Where things are
- `originals/`: every zip as received: the four baseline packs, the handover, the source, the startup gate and the M-17 record. Keep them untouched.
- `handover/`: the extracted handover. Read `handover/handover/*.md` first.
- `source/Project-Rearmed-Source/`: the source collection. `handover/source-code/` is the same collection.
- `m17-record/`: the partial Turncoat recovery.

## Open finding: refused archives (blank icons, purple "?")
Confirmed in run 033fd9b8 (0.3.2) and in the DLL bytes of these builds. The Marin, Marlon and Royal DLLs `load_package` game archives that HellForge 0.5.0-beta refuses: they are neither in its compiled `reference_data.h` list nor mod-owned packages.
- Marin: 047c26f2, 3b2c86dd, 9ba626af, a37891d8, bf2250de, cd14e14c, 0b831a7d
- Marlon: 047c26f2, 3b2c86dd, 9ba626af, f230d2d2
- Royal: 047c26f2, 3b2c86dd, 9ba626af

Unit records patched into those archives never become resident. Run 033fd9b8 showed:
- Marin: 15 model resources unavailable.
- Marlon: only 36 of 52 model resources resident.
- Royal: all 12 resident.

The 0.9.1.11 package audit called two of these refusals "housekeeping"; that was wrong.

Unconfirmed hypothesis: the authors built against a HellForge nightly (the original PC had `hellforgenightly`) that may have handled these archives differently.

## 2026-12-05 baseline run 716885fd (working folders)
The user saw no problems in game: icons and models looked right.

Log evidence:
- **Marlon:** 52/52 models resident. All seven earlier 0.3.2 runs had 36/52. Marlon 0.3.2.04 moved its models into its own session packages (92886bce, now 36 files, plus 610eca60). This is the actual fix.
- **Royal:** 12/12 resident.
- **Refused `load_package` calls are still made:** Marin 7, Marlon 4, Royal 3. They are harmless no-ops now; removing them is housekeeping.
- **Marin's asset log:**
  - Its "model unavailable" lines are logged at the first poll, before packages load, so they mislead.
  - 14 of the 15 listed units are in archives that load.
  - The BR-36C standard-magazine alias 3184cba2 exists only in refused archive cd14e14c.
  - Marin never logs "all resident". The likely cause is that alias (hypothesis).
- **Marin startup verification:** timed out after 90 s, as in every run since 12-02. AR-12, AR-25, BR-36C and R-14 stayed at stage4 (captured field values did not match): 20/24 verified this run. Earlier runs: 24/24 or 22/24.
  - **Diagnosed:** the user's own F8 edits, saved in mods/zz.local.stats and applied by hellforge.editor after Marin, change magazine counts and reload time on exactly these four guns. Marin's `rc_verify_fields` requires its exact values, so these four never verify and startup polls until the 90 s timeout.
  - **Effect:** harmless to gameplay; the guns run with the user's values. Polling and the timeout warning are the only cost.
  - **Proposed fix:** on a mismatch, accept the field if `get_live` shows its base (the value without editor/local-stats edits) equals Marin's value.

## 2026-12-05: Marin 0.3.2.03 (installed, untested in game)
- **Change:** `packs/marin/src/guns.c` `matches()`. When a field does not read back as Marin's value, it is accepted if `get_live` reports Marin's value as its base, i.e. only the player's F8/Local Stats edit differs. Every other mismatch still fails. Accepted fields are logged once each: "keeps the player's own edit".
- **Test:** new `packs/marin/tests/user_edit_test.c` passes (build line in the file).
- **Old fixture:** `guns_test.c` fails at its first assert on both the original and the changed source. It is stale: its stub API has no add_attachment. Pre-existing, not fixed.
- **Rebuild check:** a rebuild of the unchanged source has the same strings as the installed 0.3.2.02 DLL (eecf6248...); only a .buildid section differs. So the source matches what was installed.
- **Installed:** `mods/rearmed_marinkunzie/marin_guns.dll`, sha256 2905c8d4..., manifest version 0.3.2.03. The 0.3.2.02 DLL and manifest are in `mod-backups/rearmed-marin-0.3.2.02-dll-20261205/`.
- **Co-op:** friends need the same Marin version.
- **Expected in game:** Marin logs "all24 guns ... startup polling stopped" with no timeout, plus "keeps the player's own edit" lines for R-14/AR-12/AR-25/BR-36C.

## 2026-12-05 run fc6e62ba (Marin 0.3.2.03)
- **Gun verification:** all 24 guns verified, none stuck at stage 4. 14 "keeps the player's own edit" lines, all DamageInfo fields of four damage rows (28d, 291, 293, 2a2), so the 0.3.2.03 fix worked.
- **Remaining timeout:** "startup verification timed out" still logs. The cause is the model-residency check (`marin_assets_ready`): its "model unavailable" list was never cleared, matching the refused-archive / BR-36C alias finding. Gameplay was not affected.

## 2026-12-06: Marin 0.3.2.04, F8 armory traits (installed, untested in game)
- **Problem:** F8's Armory page offers Trait 1-5 (LoadoutEntryComponentData +12..+28) for every Marin weapon, but picks never stuck. HellForge refuses set_live there with "the entity has no record of its own" (run 36e98c44, AR-12), so the editor never saved them. HellForge's record lookup (fields.c `EditRecord`/`NoRecordReason` at 806685d8) does not find a mod weapon's loadout row, even with own_all. Marin reaches that row itself (`private_table_record`, table 29).
- **Change:**
  - New `src/traits_editor.c` hooks get_live/set_live (priority 121). It answers only Trait 1-5 of Marin's own weapons (24 guns plus the enabled additions), accepts only the editor's 25 listed values, returns HF_APPLIES_RESPAWN, and passes everything else through.
  - The picks are a layer: Marin's own trait writers (`rc_set_penetration_trait` / `rc_add_weapon_trait` / `rc_remove_weapon_trait`) now work on Marin's base, and the player's picks are put back on top in either order. Reset returns a slot to Marin's value.
  - A pick made before the record exists is held and applied with Marin's setup.
- **Test:** new `tests/traits_editor_test.c` runs the real writers against a fake table 29: PASS. `user_edit_test.c` still passes (build line now includes traits_editor.c).
- **Installed:** `mods/rearmed_marinkunzie/marin_guns.dll` sha256 a9f4ca26..., version 0.3.2.04. The 0.3.2.03 DLL and manifest are in `mod-backups/rearmed-marin-0.3.2.03-dll-20261206/`.
- **Expected in game:**
  - Marin's log has "Marin F8: armory Trait 1-5 of N Marin weapons answered here".
  - Picking a trait logs "Marin F8 traits: <entity> Trait k set to ...", and the armory shows it after re-equip.
  - The pick is in hellforge-editor/mod-stats.json and survives a restart.
- **Note:** traits are armory labels as far as anyone has checked (HellForge marks their gameplay effect unverified). Real armor penetration and status effects are the damage fields.
- **Not done:** Marlon and Royal. Their trait rows use other link kinds (Marlon: `private` plus two per-weapon links; Royal: `royal`) and need the same layer in their own packs.

## 2026-12-06: Marlon 0.3.2.06 and Royal 0.3.2.03, F8 armory traits (installed, untested in game)
- **Change:** the same trait layer as Marin 0.3.2.04, in each pack's `src/traits_editor.c`. Weapons registered:
  - Marlon: guns, MG-43C set, Covenant, the two support weapons.
  - Royal: guns, Foreclosure, M-100S Chaingun.
- **Writers in each `native_compat.c`:**
  - Marlon: `rc_set_penetration_trait`, `rc_add_explosive_trait` and `rc_set_incendiary_trait` work on the pack's base.
  - Royal: `rc_set_penetration_trait` works on the pack's base.
  - Both: `rc_set_loadout_category` runs under the same lock and keeps the picks.
- **Version numbers:** Marlon skips 0.3.2.05, which the authors' Muster pilot used.
- **Rebuild check:** an unchanged HEAD rebuild of Marlon and Royal has the same strings as the installed 0.3.2.04 / 0.3.2.02 DLLs (only .buildid differs).
- **Tests:** `tests/traits_editor_test.c` in each pack passes, adapted to that pack's writers.
- **Installed:**
  - Marlon sha256 b5dc97d2...
  - Royal sha256 be0f522f...
  - Backups in `mod-backups/rearmed-marlon-royal-dll-20261206/`.
- **Marlon template fix:** the Covenant's five Trait rows linked to 0x96af27bce4880e26 (the kinetic_model_trials Liberator) instead of the Covenant 0xd34c1be9c9a032e5. Fixed in `metadata/rearmed-editor-template.json` and the installed copy. The Covenant's other rows still link to that Liberator id; not checked whether that is intended.
- **To check in game:**
  - Royal's Defoliator row link has no entity id (`royal|trio/defoliator/one_handed|LoadoutEntryComponentData|12`). See whether its edits reach the hook ("Royal F8 traits" log line).
  - For each pack, the "<Pack> F8: armory Trait 1-5 of N ... weapons answered here" line.
- **Co-op:** friends need the same three versions.

## 2026-12-06: authors' update installed (replaces our local builds)
Eight zips arrived in mods/ (11:27). Prebuilt DLLs only, no source (except the Catalogue gate, unchanged). Each was unpacked to a folder in mods/ (`mod-hash` folder = zip for all eight; Marin's game content rebuilt with `assets-rebuild`), the zips moved to `originals/`, and `HellForge.Cli mods` lists all enabled, none unsupported.

| Folder | Mod id | Version |
|---|---|---|
| rearmed_marinkunzie | armscompanies.marinkunzie.rearmed | 0.3.2.06 GPU Sidecar Repair Test |
| rearmed_marlon | armscompanies.marlon.rearmed | 0.3.2.09 GPU Sidecar Repair Test |
| rearmed_royal | armscompanies.trio.rearmed | 0.3.2.03 Rifle+SMG Side Modules Test (NOT our 0.3.2.03) |
| rearmed_attachments | armscompanies.zz-attachments.rearmed | 0.3.2.22 Startup Retry Test |
| rearmed_flash | armscompanies.flash.rearmed | 0.3.4 (new here) |
| rearmed_freelancer | armscompanies.freelancer.rearmed | 0.3.2 (new here) |
| armscompanies_armoury_overhaul | armscompanies.armoury-horizontal-test | 1.0.1 (experiment, new here) |
| catalogue_startup_gate | aaa.rearmed.catalogue-startup | 0.1.0 (experimental; same zip as before) |

Our builds (Marin 0.3.2.04, Marlon 0.3.2.06, Royal 0.3.2.03 local) are moved whole to `mod-backups/rearmed-local-builds-20261206/`. Their source stays in git here.

None of our changes are in the new DLLs (no "F8 traits" / "keeps the player's own edit" strings). To carry over, needing the authors' current source (our source tree is 2026-11-28, older than these builds):
- F8 Trait 1-5 layer (`traits_editor.c` + base-view writers) for Marin, Marlon, Royal; Flash (45 `private|` trait rows) and Freelancer (35 `freelancer|` rows) would need it too.
- Marin 0.3.2.03 verification fix (accept the player's own F8 edit when get_live's base matches).
- Marlon template: the Covenant's Trait rows still link to 0x96af27bce4880e26 in 0.3.2.09 (should be 0xd34c1be9c9a032e5). Data-only; could be patched in place.
- Version numbers: their Royal 0.3.2.03 clashes with our local 0.3.2.03; next local builds must be above their numbers.

## 2026-12-07: authors' source received; our fixes ported (installed, untested in game)
- **Source:** `Rearmed-Six-Packs-And-UI-Full-Source-20261207` (zip in Downloads; also unpacked in mods/, not a mod). Copied to `source/Project-Rearmed-Source-20261207` (git 56fb398). Its versions.json DLL hashes equal the installed 2026-12-06 builds, and a rebuild here has the same strings as each installed DLL. Build: `python -I tools/build.py --hellforge C:/Users/JR/HellForge --tests` (output in `.build/`, all focused tests pass). Older tree `source/Project-Rearmed-Source` is now history.
- **Ported** (three-way merge of our 0.3.2.03-0.3.2.06 changes, no conflicts; the authors had not touched native_compat.c/.h):
  - Marin 0.3.2.07: F8 Trait 1-5 layer + startup check accepts the player's own edits.
  - Marlon 0.3.2.10: trait layer + Covenant Trait rows linked to 0xd34c1be9c9a032e5 in `runtime/rearmed-editor-template.json`.
  - Royal 0.3.2.04: trait layer (above the authors' 0.3.2.03).
- **New:** the same trait layer in Flash 0.3.5 (guns, P-1911/APW-2, Executioner; `rc_set_penetration_trait`, `rc_set_suppressed_trait`, `rc_set_loadout_category` on the base) and Freelancer 0.3.3 (guns; `rc_set_penetration_trait`, `rc_add_effect_trait`, `rc_set_loadout_category`).
- **Tests:** `tests/traits_editor_test.c` passes in all five packs (Flash/Freelancer adapted to their own writers); Marin `user_edit_test.c` passes (stub added for the new `marin_side_addition_ready`). Line in each test file.
- **Installed:** DLL + manifest (+ Marlon template) copied into mods/rearmed_*; sha256 Marin 557f2f96, Marlon c64ddaab, Royal fc558ffc, Flash e5fe1705, Freelancer e118f5fa. The authors' DLLs/manifests in `mod-backups/rearmed-authors-dll-20261207/`. `HellForge.Cli mods`: all enabled, none unsupported. Attachments, UI overhaul unchanged.
- **Not ported:** Flash/Freelancer startup checks still require exact values (same as Marin before 0.3.2.03); a timeout there would mean the player's F8 edits on those guns.
- **Also in mods/:** `Rearmed-MarlonBRVP-Science-Division-0.1.19-Self-Radiation-Only-Test.zip` (arsenal.rearmed.science), not in the source bundle.
- **In game, check:** "<Pack> F8: armory Trait 1-5 of N ... answered here" per pack; a tag pick logs "<Pack> F8 traits: ... set to ..."; armory shows it after re-equip; survives restart. Co-op: friends need the same five versions.

## 2026-12-07: enlarged-table fix (installed, untested in game)
- **Problem:** since 12-06 about 138 mod weapons load (Flash, Freelancer, Science Division added). HellForge then grows LoadoutEntry (component 29) from 386 to 610 slots ("growth: component 29 grown from 386 to 610" in modloader.log; runs 556350b7, 5b4b58ef, 168a402e, ff40a84f). Every pack's table lookup required the vanilla size, so every gun waited at stage 3 (category/trait writes) until "startup verification timed out", and the F8 trait layer could not find rows either. Run 97543faf (105 weapons, no growth) finished normally.
- **HellForge layout (table_growth.c RebuildTable at 806685d8):** only the index is rebuilt at the new slot count; row numbers and the records after the index are unchanged; the header's size (+20) is slots*16 + the same tail. Tables that can grow include 29, 76, 89, 111, 117, 158, 233, 236 (table_growth_sites.h).
- **Fix:** `rc_grown_slots` reads the slot count from the header: the vanilla count, or a larger one that fits exactly (at most 2048); anything else is refused as before. Applied to every lookup: `private_table_record_status` (all six packs), `native_record` (Marin, Marlon, Attachments), Marin `additions.c` `table_row`, Royal `checked_records.h`, and the direct table 233/236 reads in Freelancer (`rc_copy_equipment_pose`, `rc_fit_breacher_sidearm`) and Royal (pose copy, WeaponData copy, aim capture log).
- **Tests:** each pack's `traits_editor_test.c` now also runs with `-DSLOTS=610u` and checks a malformed size is refused: all 10 pass. Authors' 32 focused tests pass; their category tests (Flash, Freelancer, Marlon, Royal), Freelancer sidearm, Marlon swp_pose and Royal groundskeeper_equipment tests pass.
- **Installed:** Marin 0.3.2.07 0a8412ad, Marlon 0.3.2.10 cc7dc64b, Royal 0.3.2.04 9a777215, Flash 0.3.5 ae8dd11a, Freelancer 0.3.3 a4e2da53 (same versions as the untested port builds, replaced), Attachments 0.3.2.23 fb10e34a (was the authors' 0.3.2.22; that DLL in `mod-backups/rearmed-authors-dll-20261207/`). Port builds in `mod-backups/rearmed-traits-port-dll-20261207/`.
- **Not fixable here:** Science Division (arsenal.rearmed.science) has no source in the bundle; it may have the same fixed-size lookup.
- **In game, check:** no "waits at stage3" / "startup verification timed out" lines while modloader.log shows component 29 grown; "all ... verified" per pack; then the F8 trait checks above.

## 2026-12-07: Hold-R flashlight crash on launcher hosts (Attachments 0.3.2.24, installed, untested in game)

- Crash (12-03, repeatable): switching the laser/flashlight off with Hold-R crashed at game.dll+0x74d5c5, inside the flashlight mode cycle (0x74d3d0), which looks up the light row of the weapon's linked child without checking it exists.
- Cause: the stale-child Wield guard clears the runtime child link on every launcher host (slot 1) and underbarrel host (slot 3). But the flashlight-cycle guard (priority 300) only checked slot-3 light hosts. A slot-1 host such as BR-36C (0x21dc68bb) went straight to native code with a cleared link.
- Fix (`packs/attachments/src/child_guard.c`, `guarded_cycle_host`): every guard host gets the light-row check. A cleared link or a child with no light row refuses the cycle (returns 0); a real light child and all other weapons go to native code unchanged. The side-rail hook (priority 1200) runs first and swaps in its light, so rail lights are unaffected.
- Test: `child_guard_test` has a launcher-only host case that fails on 0.3.2.23 and passes now. Full build and all tests pass.
- Installed sha256 7d377ad5…; 0.3.2.23 backed up in `mod-backups/rearmed-traits-port-dll-20261207/attachments-0.3.2.23/`.
- To check in game: on BR-36C with a laser/flashlight, Hold-R through every mode, off included; no crash.
