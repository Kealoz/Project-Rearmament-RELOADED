Startup GPU sidecar repair —29 November2026
Replace BOTH Marin and Marlon: Marin0.3.2.06 +Marlon0.3.2.09.
Keep Attachments0.3.2.18 andRoyal0.3.2.03. One version of each enabled.

The previous mount-position writer copied an archive CPU table without its
GPU sidecar, then repacked the missing GPU data as empty. The game crashed
copying a missing model buffer while loading9ba626afa44a3aa3 before the ship.
This repair restores every original GPU/stream payload from the working side
rollout. New CPU mount positions, UI fix and BR14L/BR70 side-node fix retained.
No manufacturer code, animation clips, stats or attachment identities changed.

Every original archived resource GPU/stream compared byte-for-byte to the
working baseline, using the finished ZIP's actual resource slices. ZIP CRC,
full payload readback and HellForge CLI mod hash checked.
Startup and in-game confirmation still required. Grip hand-pose fix remains
pending the read-only native-assignment capture; no pose changes included.
