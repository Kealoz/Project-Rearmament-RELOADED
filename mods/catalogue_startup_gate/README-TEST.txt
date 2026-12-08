CATALOGUE STARTUP GATE 0.1.0 - EXPERIMENTAL
For the currently installed HellForge0.5.0-beta, SDK20 /game25480438.

Add this ZIP as ONE ADDITIONAL mod alongside the working four Rearmed0.3.2
packs and the same other mods you used for the failing test. Do not replace
the four packs; keep their safety guard. Fully close/restart the game.
Its aaa.rearmed.catalogue-startup ID intentionally initializes before the
Arms Companies packs. It is a prebuilt SDK20 mod with source included.

This does NOT load a second catalogue or reload an already allocated one.
HellForge already completes mod initializers before StateMoves. This prototype
starts a small early installer while those initializers run. If it catches
the two decoded native state-constructor entries in time, it holds their
entry until HellForge emits GAME_LOADED (after its own catalogue expansion).
It never changes catalogue rows, native size constants, models or stats.
The existing SDK hook manager owns the two entry hooks. No frame callbacks.

It can MISS a constructor already running, or one that starts before the
decoded code can be hooked. It is NOT a guaranteed cure. Its installer ends
after at most60seconds; an intercepted constructor waits at most20seconds,
then falls back to normal startup. A confirmed late/missed/timed-out run is
NOT repaired. Keep the existing in-game failure warning and menu guard.
This milestone does not promise every mod's GAME_LOADED callback has finished.
Do not enable other catalogue timing experiments together with it.

WHAT TO CHECK / SEND BACK
Keep the whole session log. The mod log is
mod-aaa.rearmed.catalogue-startup.log.
ARMED alone is not success. ENTERED then RELEASED with GAME_LOADED=1 and
capacity40960 is the useful timing capture. Also verify the core modloader
log's successful StateMoves40960/1024 line and no backend registration
rejections. MISSED/DECLINED/TIMEOUT means no working fix was demonstrated.
Compare with the same mod set without this additional ZIP. One healthy
launch alone does not establish reliability; the baseline race is intermittent.

Offline tests exercise both real assembly adapters, argument/register/XMM/
flags/LastError preservation, a held constructor released by GAME_LOADED,
timeout/shutdown release, opcode gates, allocated-state refusal and partial
installation pass-through. Actual early installation/game startup and co-op
still require testing. Everyone needs the same version for co-op trials.
If startup hangs or crashes, disable this additional mod and keep Rearmed0.3.2.

Research: HellForge native/mod-loader/hellforge_modloader.c and state_moves.c
(https://github.com/SkyeShade/HellForge). StateMoves layout remains entirely
HellForge's responsibility. No installed files, profiles or game memory were
changed while creating this test. Do not publish as a proven fix.
