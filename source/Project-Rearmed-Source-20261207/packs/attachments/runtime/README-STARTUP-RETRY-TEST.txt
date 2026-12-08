SIDE MODULE STARTUP RETRY TEST 0.3.2.22

Confirmed failure: session 4d2e945d561b492ca939c06e69fcf673 attempted side-module bridge setup with both UnitHasNode/UnitNode table entries unavailable. Setup ran only once and could never recover; choices remained withheld until timeout.

This candidate checks those exact engine pointers and native code witnesses before installing any side-module hooks. Missing tables are polled on the existing game-thread dispatcher every 250 ms for up to 90 seconds. Setup installs once when ready. Incompatible code, timeout or a refused hook chain fails closed and is never replayed. Entity readiness and engine readiness may arrive in either order.

All 21 regression tests passed. Every model, material, texture, animation, ID, stat and existing data asset is byte-identical to 0.3.2.21. Retains equipped accessory component-1 repair and paint/grip fixes. Live startup and equipped visual testing remain required. This does not claim to fix the separate intermittent ship_intro loading stall.
