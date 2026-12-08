# Rearmed: six packs and the UI overhaul â€” source snapshot

Prepared 7 December 2026 from the source trees matching the seven installed builds.

| Module | Version | DLL |
|---|---|---|
| marin | 0.3.2.06 | `marin_guns.dll` |
| marlon | 0.3.2.09 | `marlon_guns.dll` |
| royal | 0.3.2.03 | `royal_guns.dll` |
| attachments | 0.3.2.22 | `rearmed_attachments.dll` |
| freelancer | 0.3.2 | `freelancer_guns.dll` |
| flash | 0.3.4 | `flash_guns.dll` |
| ui-overhaul | 1.0.1 | `armoury_horizontal.dll` |

Each selected tree has a historical compiled DLL with the exact same SHA-256 as
its installed mod archive. `versions.json` records that correspondence. This is
a source export of those builds, not a new game release or a claim that pending
in-game bugs have been fixed.

## Included

- Complete production C/C++ source, generated headers, inline code and stat tables.
- The retained source tests, plus a portable focused build/test runner.
- Actual installed manifests, editor templates/tokens, registry files, icons,
  data recipes, credits and other small runtime metadata under `packs/*/runtime`.
- The matching HellForge SDK header snapshot and its licence/tool-version pins.
- Exact version/binary provenance, historical verification reports, checksums.
- Historical generator/build/asset-processing scripts under `development-tools`.
- The existing private handover notice and contributor credits.

## Layout

`packs/<key>/src` is the production source. `packs/<key>/tests` retains its tests.
For the UI, the implementation is `packs/ui-overhaul/src/layout.c` and the fixture
is `packs/ui-overhaul/tests/layout_test.c`.

`tools/build.py` is the portable build entry point. `tools/assemble.py` can combine
a rebuilt DLL with the matching original archive's unchanged asset payloads.
`test-support` contains the supplied fixture stubs and the HellForge editor header
needed by some retained C++ catalogue tests. See `SOURCE-MAP.md` for module roles.

## Build

Requires Windows, Python 3.10+ and the Zig compiler provided with HellForge.
The SDK headers are bundled; the compiler, C/C++ standard library and Windows
headers come from the external Zig installation. No game needs to be running.

```powershell
python tools/build.py --hellforge "D:/Your/HellForge" --tests
python tools/build.py --hellforge "D:/Your/HellForge" --pack royal
```

Alternatively pass `--zig "D:/path/to/zig.exe"`. Build outputs go under `.build`;
these commands do not install a mod, launch a game or change a profile. The runner
builds all production translation units with strict warnings. Its focused test
profile runs the shared attachment-controller fixtures, manufacturer dispatcher
and verified-field fixtures, and the UI layout fixture. Additional historical
tests are included as source but are not all run by that profile.

## Assets and packaging

This is the full **code** package. Compiled game patch archives, game-derived
models/textures/audio, original Blender/replacer projects, compiler caches and
DLL/PDB/object binaries are not embedded. Each pack's `asset-requirements.json`
lists the exact original archive and omitted payload paths/hashes. Keep the
matching mod ZIPs separately if you want to produce a complete installable mod.

```powershell
python tools/assemble.py --pack royal --asset-zip "D:/mods/Rearmed-Trios-Royal-Armoury-0.3.2.03-Rifle-SMG-Side-Modules-Test.zip"
```

That command verifies the original ZIP's checksum and replaces only its code DLL
in a new archive under `dist`. It leaves the input archive and installed mods
untouched. For edited manifests/assets, adapt that packaging step deliberately;
do not mix asset baselines from another version.

Historical scripts retain their original workspace paths and one-shot assumptions.
They are supporting development source, not the recommended build entry point.
Do not run them against a live install or baseline without reviewing their inputs.

## Rights and validation

`CONFIDENTIAL-NOTICE.txt` is copied unchanged from the owner's prior private
handover and retains its named-recipient restrictions for original project work.
Third-party terms remain applicable: `sdk/LICENSE-SDK`, `licenses/`, `CREDITS.md`
and individual source notices. The included editor test-support parser/headers are part of
HellForge outside its SDK; the HellForge GPL/exception notices are supplied.

`verification/current-build.json` records this export's fresh validation. Historical
reports are labelled separately. Compilation and fixture results do not establish
in-game, multiplayer or cross-version compatibility.

### Historical fixture limits

The Royal and Freelancer `editor_catalog_test.cpp` files refer to older generated
editor-fixture directories that are no longer retained. Their test source and the
HellForge parser source are included, but those two old data fixtures must be
regenerated before running those historical tests. They are not part of the
portable focused test profile; current editor templates and tokens are included
under each pack's runtime metadata. No production-source dependency is missing.
