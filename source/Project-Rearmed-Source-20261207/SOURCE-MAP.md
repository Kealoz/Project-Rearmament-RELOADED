# Source map

## Six Rearmed packs

- **Royal**: `guns.c`, generated stats/loading tables, native compatibility edits,
  Legacy visuals/menus, Resolute handling, Groundskeeper and support registration,
  HUD/editor integration, checked field writes, catalogue protection and dispatcher.
- **Marin**: weapon/addition registration, generated private stats/attachment/editor
  tables, menu filtering and persistence, visuals/native compatibility and safety.
- **Marlon**: weapon/support registration, native magazine/view/reload compatibility,
  Covenant/MG-43C/SWP handling, secondary policy, menus, side slots and editor wiring.
- **Freelancer**: weapon registration and private fields, attachment/armoury/editor
  policies, sidearm handling, paint/model compatibility and menu safety.
- **Flash**: weapon registration and generated fields, edited weapon models' attachment
  configuration, Executioner/new weapon handling, camos, HUD/editor and menu safety.
- **Attachments**: shared attachment registry/behaviour, child/delta guards, launcher
  mode labels and runtime, previews/paint composition, scope profiles, grip targets,
  side-module controls, persistence, bounded startup readiness and catalogue safety.

The authoritative file contents live in each pack's `src`; filenames vary between
manufacturers. Generated `.h` and `.inc` files are necessary production source,
not disposable build output. Keep private IDs, native hook guards, register bridges
and persisted attachment identities together when adapting a feature.

## UI overhaul

`ui-overhaul/src/layout.c` implements the installed 1.0.1 native armoury layout,
widget hooks, attachment/pattern presentation, statistics and preview layout.
`ui-overhaul/tests/layout_test.c` supplies its mocked native-layout fixture.
The installed UI build has no separate shipped XAML payload: its runtime changes
are implemented by this C source.

## Building and tests

Use `tools/build.py`, not old workspace-specific generators. SDK conventions differ:
several callback/subscription APIs return 0 for success while the game-thread
registration API returns 1. Follow the actual header contract at each call.

The attachment fixtures test contracts such as ownership/foreign forwarding,
preview composition, model-record safety, grip assignment, side-module control,
paint state, persistence and startup retry. Historical tests can reflect older
expectations; review the version before broadening the focused test profile.

## External requirements

The compiled native assets remain in the matching original mod ZIPs. Their exact
paths and hashes are documented per pack. Imported game resources and third-party
models/materials do not become original project code because this source package
references them. Profile/account data, credentials, game DLLs and memory dumps
are not included in this export.
