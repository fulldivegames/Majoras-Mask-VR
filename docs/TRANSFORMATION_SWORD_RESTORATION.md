# Transformation sword restoration — November 14, 2026

Report: removing Goron Mask could leave Kokiri in the hand/world while inventory still showed Gilded. The exact headset sequence has not been reproduced. Source inspection confirmed independent equipment, button and held-action assignments that can disagree.

The fix uses owned sword equipment as the authority for Human Link's normal sword:

- The native player-initialization hook reconciles stale Kokiri/Razor/Gilded B assignments after any transformation. Normal and fast transformations both initialize through this hook.
- B queries and VR wheel/holster/carried-object restoration cannot draw an obsolete normal sword upgrade.
- Native cutscene sword drawing uses the owned upgrade instead of hardcoding Kokiri for Human Link. Both the held item ID and action agree with inventory, so weapon mesh and damage identity agree too.
- The other forms' native B attacks, temporary bow/bomb/bombchu assignments, disabled buttons, empty/contextual B actions, Fierce Deity and Great Fairy swords remain separate. Ownership, shields and Razor durability are not rewritten. Giant's Mask retains Human equipment rules.

Private weapon-comparison fixtures now set matching owned equipment before drawing a requested test sword. The production restoration rule remains active in those fixtures. Their full combat scenarios were not rerun for this patch.

## Verification

Run `python tools/check-transformation-swords.py` from the project root. It builds a silent isolated Windows executable using real native headers and extracted production function bodies. Animation, object-loading, sound and icon-upload callbacks are substituted; no game process or player save is opened.

- Pre-fix source: **255 failures in 600 assertions**.
- Patched source: **600 assertions passed** across sword tiers, stale assignments, all player forms, and equipment boundaries.
- Complete affected native C files and their generated wrappers passed Android compiler syntax checks. Public and private-test VR menu translation units passed as well.
- Regenerated native local-storage copies and reflection providers match the edited source hashes. Persistent-local declarations are unchanged (44 interface locals, 27 player locals).

Evidence: `tests/artifacts/transformation-swords-check.json` and `build/transformation-swords-check/`. Source rollback: `backups/before-transformation-sword-20261114/`.

This is equipment-function and compilation evidence, not a live headset transformation/animation test or a full-game regression pass. No APK/Windows game package was rebuilt, installed or published for this change. Version and release notes are unchanged.

For the next headset build, verify Gilded and Razor remain the same visible sword after wearing/removing Deku, Goron, Zora and Fierce Deity masks, with fast transformation both off and on. Repeat a wheel/holster draw after returning; check Giant's Mask at its permitted fight separately. Normal Razor wear should still downgrade a genuinely broken Razor sword.
