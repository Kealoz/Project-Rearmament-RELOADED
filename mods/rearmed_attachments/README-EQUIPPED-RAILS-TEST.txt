EQUIPPED RAILS TEST 0.3.2.21
Includes 0.3.2.20 side module camo inheritance and 0.3.2.19 grip hand poses.

The native equipped accessory path uses component 1 model references. The four privately owned rows still named the vanilla donor visuals, despite their UnitComponentData naming our private models. Read-only capture on AR-70 Quorum confirmed vanilla e6b6467135035059 and 7441b048b94491fc were rendered. This candidate updates only the four owned accessory model rows after validating their ownership, donor values, unit records, scale and native lookup code. On write failure the previous values are restored. Vanilla rows and all model/texture/animation assets remain unchanged.

20 automated checks passed, including ownership, idempotence, stale/foreign row rejection and rollback. Native equipped model readback and visual checks are required before accepting this candidate.
