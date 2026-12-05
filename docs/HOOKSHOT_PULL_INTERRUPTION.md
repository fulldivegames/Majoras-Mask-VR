# Hookshot pull interruption — November 25, 2026

## Report and diagnosis

A player reported flying through the ceiling after pressing a button during an upward hookshot pull in normal Stone Tower Temple's boss-door room. The exact room/headset sequence has not been replayed. The shared failure is reproduced with real native hook/player function bodies in an isolated, silent executable.

The native player action `Player_Action_HookshotFly` advances by the velocity supplied by the hook actor. Its animation suppresses ordinary movement/collision processing until the hook reattaches and the action finishes. VR stow/sword/equipment helpers could change `heldItemAction` during that action. On its next update, `ArmsHook_Shoot` sees that Link no longer holds a hookshot and removes the tip. The normal reattachment never happens; the player action can retain its last upward velocity indefinitely. Native Two Ship's ordinary action ownership avoids those VR equipment shortcuts.

Prior findings reused: tracked hookshot sockets from Preview102, pending native action ownership from Preview218, and the earlier unreproduced Stone Tower void report. A similar symptom alone was not treated as proof. The reproduction supplies the missing evidence for this specific ownership failure.

## Plan and implementation

The plan was established before implementation: preserve native pull ownership, prevent VR equipment/grab/climb takeovers, retain tracked poses and native movement/retraction/landing, then compare old/new behavior and compile the affected callers. No room-specific collision patch or invented ceiling/floor threshold is used.

`NativeHookshot.h` identifies the native flying action, its flag and the initial hook-parent attachment frame. The shared predicate guards eleven native VR entry points. Physical interactions, sword shortcuts, climbing acquisition, queued masks, stowing and wheel selection yield while that ownership is active. Wheel requests are consumed before any assigned C-slot mutation; they do not become deferred actions after landing.

Tracking eligibility is kept separate from action eligibility. Muzzle calculation, right-hand socket updates, hook/chain rendering, native player flight, native collision processing and landing code are unchanged. Mask gesture availability does not change the worn-mask identity or overlay. Physical pushing retains its existing native body-action and ground requirements; no pushing behavior was changed.

The guards have constant cost, add no allocations, file writes, scene traversal, geometry queries, draw calls, rendering passes or texture/shader changes. This is a source/performance review, not an FPS measurement or a guarantee about every device.

## Three verification passes

1. **Ownership and state reproduction:** the old code fails 338 of 1,672 assertions; the repair passes all 1,672. Tests use actual hook travel, reattachment and player-flight functions, native vector math and real game headers. Tested boundaries include stow/sword interruption, pre-action attachment, final reattachment, all ordinary player forms, unrelated riding parents, normal outbound cancellation/retraction, and restoring equipment after landing.
2. **Native behavior and callers:** 288 trajectories match between old and new code for uninterrupted pulls, ordinary button presses, native forced cancellations and target loss. Directions include upward, horizontal and diagonal pulls, with both hand offsets, three tracking scales and moving/static attachments. All eleven inactive guard paths retain the exact prior function bodies, including the earlier sword-restoration fix. The native physics/action functions and tracking/render-pose functions also compare unchanged. The previous sword-restoration suite still passes 600 assertions.
3. **Compiler and generated-source integration:** fourteen Android compiler syntax checks pass across the original/generated player units and public/private variants of the affected C++ callers. Compiler-derived player storage/reflection copies were regenerated, source hashes match, and the 27 persistent-local declarations are unchanged. Windows native-header/function tests compile and link as isolated executables.

Run `python tools/check-hookshot-pull.py` from the project root. `--functions-only` runs the state/caller checks without repeating compiler checks. On a checkout without the local rollback, candidate checks remain runnable but before/after reproduction is unavailable.

Evidence:

- `tests/artifacts/hookshot-pull-check.json`: behavior and compiler checks.
- `tests/artifacts/hookshot-pull-functions.json`: final behavior and source-equivalence checks.
- `tests/artifacts/transformation-swords-functions.json`: prior sword-fix regression checks.
- `build/hookshot-pull-check/`: source-derived test inputs and logs.
- `backups/before-hookshot-pull-20261125/`: exact pre-edit files and hashes.

## Limits and delivery status

Scene, animation, sound, rumble and rendering callbacks in the isolated executable are substitutes. These results do not certify the actual Stone Tower collision mesh, stereo appearance, full game, or headset performance. The reproduction's completion limit is a test assertion, not a production motion clamp.

The source fix is shared by PCVR and Android. No game package was rebuilt, installed or published; version, release notes and README were not changed. Only isolated test executables were built. No player saves/settings, game processes or devices were accessed. A later headset build should replay the actual boss-door-room recovery pull with stow/item buttons and confirm normal landing, then check one ordinary wall pull and airborne retraction.
