ATTACHMENTS0.3.2.19 — recovered grip hand-pose test
Replace Attachments0.3.2.18 only; restart the game.
Keep Marin0.3.2.06, Marlon0.3.2.09 and Royal0.3.2.03.
Flash0.3.4/Freelancer0.3.2 candidates remain compatible if normally used.

Advanced Angled Foregrip: use native AngledGrip hand shape.
45-Degree Vertical Grip: use native VerticalGrip hand shape.
Advanced Vertical Grip: use native VerticalGrip hand shape.
The three original models and IK_left target transforms are unchanged. Native
8230C9..8231CD selects the underbarrel child and binds that IK_left target
separately from the character hand-shape selector at CWC4856. All three
original selectors were captured intact on the native and SDK-cloned items.
This test replaces only each private clone's known unused pose-variant token.
Both registered rollout groups are covered; vanilla definitions are untouched.

No models, GPU payloads, stats, attachments, paint or magazine identities changed.
Side UI fix retained. No new gameplay/animation engine hooks or per-frame work.
Strict SDK20 production build;17 shared regression tests pass, including six
private grip variants, native isolation, repeat setup and failed-write rollback.
Every original packaged asset is byte-identical to Attachments0.3.2.18.

In a mission, select each grip on the same rifle. Check support-hand position
and fingers at idle, aiming, ADS, firing and reload; then switch to a normal
vanilla grip and Nothing. Test a second manufacturer/rifle if possible. Existing
targets may still need fitting if the native hand shape does not match the model.
In-game/coop appearance not yet validated. No F4 ship utility is required.
