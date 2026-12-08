REARMED 0.3.2 - STARTUP GUARD, HE/WP LABEL AND GP31 PREVIEW TEST
Replace all four 0.3.1 packs with these four matching 0.3.2 ZIPs.
Requires installed HellForge0.5.0-beta /SDK20 /game25480438.

Fixes the 0.3.1 guard's premature native lookup: hook installation now waits
for HF_EVENT_GAME_LOADED, before weapon/entity setup or armoury use.
The guard and once-only native catalogue failure warning are retained.
Raw api->subscribe is now treated correctly:1success/0failure. The label
fixture now verifies refused subscription, retry and no duplicate success.
GP31 HE/WP preview paint is copied after native preview composition at three
reviewed armoury call sites, including paint-only updates which skip model
replacement. Existing model bridge remains. Native/gameplay/non-GP callers
and owning CWC/delta records pass unchanged. No new frame callback.

Models, textures, recipes, stats, animations, attachment choices, saved layouts
and profiles unchanged. This does not fix HellForge's catalogue startup race
or restore rejected registrations. Do not continue a mission with missing
content. If the catalogue warning appears, retain logs and restart.

Offline checks pass. Actual game-loaded startup, UI rendering, preview paints
and co-op are NOT runtime-certified. First verify all four packs load; then
check GP31 preview with Helldiver paint, change paint/default, and repeat with
GP31 Incendiary. Check initial preview, hover, Select/back/reopen and restart.
Guard hook refusal logs require investigation before customization testing.
