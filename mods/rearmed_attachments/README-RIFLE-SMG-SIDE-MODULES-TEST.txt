SIDE UI / MODEL MOUNT FIXES — 29 November 2026

Replace only these three packs; one version of each enabled:
Attachments 0.3.2.18, MarinKunzie 0.3.2.04, MarlonBRVP 0.3.2.08.
Keep the matching Royal 0.3.2.03 side-module test if you use it.

Changes:
- Native Paint lists are kept separate from attachment lists. Rail controls
  no longer remap the Pattern category or appear on the Paint panel.
- Returning to Attachments rebuilds its native cards after using a rail page.
- BR-14L and BR-70 duplicate model copies gain the missing two side nodes.
  BR-14L live preview was captured using its older 37-node model despite a
  selected side module; the duplicate package was still supplying that copy.
  Each copy keeps its own original rig/geometry/material/physics references.
- BR-36 and BR-36C side mounts lowered 25mm onto the flat side.
- Pathfinder side mounts moved back 25mm and down 15mm from the previous test.
- SWP-45 side mount lowered 70mm from the previous test to clear the handle.

No manufacturer DLL, stats, reload routing, original animation bones, clips,
materials or GPU geometry changed in this follow-up. AR-16 reload and MG-43C
first-person reports remain under investigation; file parity does not prove
that their in-game animation routing is correct.

Offline: strict SDK20 compiler; all16 shared controller tests passed, including
Paint/Attachments switching without replacing either panel's selection;
original geometry/GPU/rig checks and archive readback; ZIP CRC/hash checks.
Not yet confirmed in-game or co-op.

Test Paint -> left/right rail -> Paint -> Attachments using both keyboard
and mouse. Check BR-14L/BR-70 side previews, both BR-36s, Pathfinder, and SWP-45
handle clearance. Check select/back/reopen and restart retention.
