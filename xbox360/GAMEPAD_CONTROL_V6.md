# Stronghold C17 gamepad comfort slice — V6

Branch: `integration/gamepad-comfort-v6`

The patch aligns the existing C17 input primitives with the approved Xbox 360 RTS layout without introducing a second controller framework.

## Slice A — normalized stick and trigger state

- LS drives camera translation; RS drives the focus cursor.
- Radial deadzones are 12% for LS and 8% for RS.
- LS uses a cubic response curve; RS remains linear for precise pointing.
- LT + LS-Y routes vertical LS input to fine zoom and suppresses camera-Y movement.
- LB/RB boost camera speed by 1.3x outside SQUAD and MENU. They remain available to squad/menu routing in those contexts.
- Input edges and normalized axes are exposed in one C POD state. Call once per fixed 60 Hz simulation frame.

## Slice B — contextual command router

- D-pad selects Defence/Food/Troops/Support and enters BUILD.
- Y toggles BUILD/SQUAD; X enters TEMPLATE in BUILD.
- LB/RB select the next/previous squad group in SQUAD.
- RT sets Attack/Chase in SQUAD and advances the build catalogue in BUILD.
- LT tap cycles zoom presets in IDLE/BUILD/TEMPLATE; in SQUAD it toggles Patrol/Hold. LT + LS-Y is fine zoom and consumes the tap.
- B cancels; a clean second B within 12 simulation frames performs the universal reset. Any intervening button, trigger or stick movement beyond the 8% radial activity threshold invalidates the double-tap.
- Back opens the pause/menu context; Start opens quick settings or applies settings in MENU.
- MENU owns D-pad/A/B/Back/Start/LB/RB. D-pad diagonals move both axes and consume the frame; navigation plus A performs navigation only. LB/RB emit previous/next-page actions.
- A confirms in IDLE/BUILD/SQUAD; TEMPLATE confirmation returns to BUILD. A is suppressed on the same frame as a context change to prevent accidental commits.

## Slice D — deterministic controller runtime

`controller_runtime.c/.h` composes the XAM translator, gamepad state update
and contextual command router behind one frame-level API. The caller supplies
the simulation frame ID; duplicate and out-of-order IDs are rejected before
input state or gesture timers advance. The runtime applies a mode transition
at the end of the current tick, so it takes effect on the next tick boundary.
The module does not invent a scheduler or claim that the diagnostic renderer
is a 60 Hz RTS simulation. The real game loop must own the fixed 60 Hz clock
and invoke this API exactly once for each accepted simulation frame.

The runtime host test covers mode transition ordering, duplicate and
out-of-order frame rejection, menu entry, invalid viewport and null input.
Strict C17, GCC `-fanalyzer`, ASan and UBSan run this test in controller CI.

## Slice C — verified XAM snapshot adapter

The pinned XSDK revision is `7ae10f3d8425e2d5088ecf0523ffcb49f3ec565c`.
Its `include/xsdk/kernel.h` defines `INPUT_GAMEPAD` with buttons, two
triggers and four signed stick axes, plus `INPUT_STATE.gamepad`. The masks
in `xam_pad_adapter.h` are transcribed from that exact header; XAM's raw
button word is explicitly remapped to `STRONGHOLD_PAD_*` rather than copied.

`main.c` now calls `XamInputGetState` once per renderer loop and passes the
snapshot through `stronghold_xam_pad_translate`. This normalizes the current
diagnostic renderer's button, D-pad, shoulder and stick bindings. It is an
adapter integration milestone, **not** a claim that the RTS command router is
connected to a Stronghold gameplay simulation. The XEX still renders asset and
MAP diagnostics; no original gameplay loop or placement/army commit callbacks
have been validated.

The adapter has a host test for every button mask, all axis/trigger fields,
single-button isolation and null arguments. The dedicated controller workflow
runs it under strict C17, GCC `-fanalyzer`, ASan and UBSan.

## Test command

```sh
gcc -std=c17 -O2 -Wall -Wextra -Werror -pedantic -fanalyzer -Ixbox360 \\
  xbox360/gamepad_state.c xbox360/tests/test_gamepad_state.c \\
  -o /tmp/test_gamepad_state && /tmp/test_gamepad_state

gcc -std=c17 -O2 -Wall -Wextra -Werror -pedantic -fanalyzer -Ixbox360 \\
  xbox360/gamepad_state.c xbox360/pad_commands.c \\
  xbox360/tests/test_pad_commands.c -o /tmp/test_pad_commands \\
  && /tmp/test_pad_commands
```

The two host tests also pass separate AddressSanitizer + UndefinedBehaviorSanitizer builds.

## Integration boundary — still open

This commit changes the reusable input/command core and its host tests. It does **not** wire these functions into `main.c`: the current XEX remains the diagnostic asset/map renderer and keeps its renderer-only XAM bindings. The existing source tree does not yet have the Stronghold gameplay simulation loop, world projection callback, native placement transaction, squad command commit or game HUD to consume these outputs. A future gameplay-loop adapter must:

1. Poll XAM/XInput once per fixed simulation tick and populate `StrongholdGamepadSample`.
2. Run `stronghold_gamepad_update` and `stronghold_pad_commands_update` exactly once for the same frame ID.
3. Apply `output.mode` through `stronghold_gamepad_set_mode`.
4. Convert the screen-relative focus cursor through the real camera/projection into the original world tile and 32×32 grid.
5. Route build/order actions through the original game's detailed validators and commit callbacks.

No fake map APIs, guessed game symbols, NAND access, or replacement economy/pathfinding are added.


## Slice E — isometric screen-to-world cursor bridge

`map_cursor_bridge.c/.h` inverts the existing isometric projection and the
verified 80,400-entry serialized MAP tile ordering. The caller supplies pointer
coordinates, explicit pixel scroll offsets, projection origin and half-tile
dimensions; the bridge returns the 400×400 tile coordinate and serialized
index only when the pointer lies inside a valid tile diamond and the result is
inside the map.

The conversion is deliberately independent of the camera structure: scroll
units are explicitly pixels, so the real renderer adapter must convert its
camera state into those same units. The host test round-trips the first,
middle and final serialized tiles and checks scroll compensation.

This is a geometry adapter, **not** a gameplay placement validator. It does
not infer terrain/building semantics from MAP sections, does not approve
buildability, and does not commit construction or army orders. The native
simulation and its original validators remain the required next integration
point.


## Slice F — renderer-matched 200x200 preview cursor inversion

`map_preview_cursor.c/.h` inverts the exact 200x200 screen-space layout
generated by `map_preview_mesh.c`. It accepts the mesh's half-tile extents
in Q16 pixels, applies the preview's documented vertical `-199 * half-height`
offset, and returns a preview pixel index only for a hit inside a rendered
tile diamond. The host test round-trips all 40,000 preview tile centers at a
1280x720 viewport and checks invalid/out-of-viewport inputs.

This is intentionally distinct from Slice E: Slice E maps the 400x400
serialized gameplay MAP lattice (80,400 entries); Slice F maps the currently
rendered 200x200 diagnostic preview texture (40,000 pixels). They are not
interchangeable. The current renderer does not yet expose a focus-cursor draw
pass or feed a world cursor into gameplay, so this module remains a tested
geometry adapter rather than claiming live cursor/gameplay integration.


## Slice G — V7.0–V7.3 CI and integration journal (2026-12-05)

- V7.0 XAM adapter, V7.1 deterministic frame runtime, V7.2 400×400 serialized MAP cursor bridge and V7.3 200×200 renderer-preview cursor inversion are recorded in the main porting journal.
- V7.3 exhaustively round-trips all 40,000 preview tile centers at 1280×720. Its returned index belongs to the diagnostic preview texture and must not be used as the 80,400-entry serialized MAP index from Slice E.
- CI run 47511907773: dedicated GAMEPAD CORE V6 job PASS; SMOKE FIRST PASS. GATE-A failed only at the public-asset exclusion test because proprietary multipart RAR archives remain in ARHIVE/. Earlier host tests in that job, including MAP/mesh/controller paths, passed in the log. G3, GATE-B and release/Xenia jobs were skipped.
- The archives are intentionally preserved; do not delete or relocate them to satisfy the public repository check. Resolve the exclusion policy separately without modifying source payloads.
- No live RS cursor rendering/highlight or gameplay-loop integration is claimed. The diagnostic renderer has no verified cursor draw pass; no physical Xbox 360 acceptance is claimed.


## Slice H — Persistent checkpoint protocol (2026-12-05)

Every completed engineering increment must update PORTING_STATUS_XBOX360.md and this subsystem journal before the assistant reports completion. Record exact changed paths, tests and outcomes, CI IDs, commit SHA, blockers, integration boundaries and the next resume action. Verify the branch HEAD and written journal content after updates. Never convert plans into completed claims; distinguish host tests, CI, Xenia and physical Xbox 360 evidence. This protocol is executed during active work sessions and is not a background process between conversations.


## Slice I — RS focus cursor in the diagnostic MAP renderer (V7.4, 2026-12-05)

The diagnostic renderer now retains the preview mesh's Q16 half-tile extents, initializes the screen-relative RS focus cursor at viewport center, and updates it from translated XAM samples using the existing 8% radial deadzone/linear RS response. On a valid 200×200 preview diamond hit, draw_frame overlays a green '+' and a label with tile coordinates and preview pixel index. The geometry remains strictly the 200×200 preview lattice; it is not the serialized 400×400 gameplay MAP.

This path is diagnostic-only. It does not claim integration with the original gameplay scheduler, world camera, placement validator or command commit. The render loop is vblank-paced; no physical-console acceptance is recorded. CI run 47516454722 (commit 8ed4c32f87196d7c8c31889eead6eb5761fd3477) was pending when this slice was written; check its result before claiming build verification.


### Slice I CI addendum — 2026-12-05

Run 47516454722: GAMEPAD CORE V6 PASS, SMOKE FIRST PASS, GATE-A FAIL at public asset exclusion because proprietary multipart RAR archives in ARHIVE/ are present. The failure occurs before XEX2 build, so this is not evidence that the updated main.c compiled. Downstream Xenia/release jobs skipped. Preserve ARHIVE/; do not claim Xenia or physical-console validation.


## Slice J — RS-to-preview composed host regression and subpixel geometry (V7.5, 2026-12-05)

- Added `tests/test_map_preview_focus.c` to exercise the actual composition: `stronghold_gamepad_update` with RS-X input → Q16 screen cursor → `stronghold_map_preview_cursor_to_tile` → 200×200 preview pixel index. Assertions cover valid initial hit, positive horizontal focus movement, no unintended vertical motion, tile change, index formula, and centered-stick deadzone stability.
- Added the test to GAMEPAD CORE V6 strict C17, GCC `-fanalyzer`, ASan and UBSan commands, and sparse checkout.
- Updated `paths.yaml` checkout block 9 to include the new test after run 47517004107 identified the SSOT mismatch.
- Expanded Fast Track PR path filters to cover XAM adapter, deterministic controller runtime, serialized MAP cursor bridge, their headers/tests, and MAP tile dependencies. A malformed first edit was corrected before this checkpoint; the workflow now uses ordinary quoted paths.
- Relaxed `map_preview_cursor.c` dimension validation from a 1-pixel minimum to nonzero Q16 extents. This matches `map_preview_mesh.c`, which can validly produce subpixel half-tile heights at 640×480.
- Added a 640×480 regression to `tests/test_map_preview_cursor.c`: derive exact mesh fit extents, select the rounded center of tile (100,100), and verify the inverse hit and serialized preview pixel index 20100.
- Removed the old test assertion that rejected Q16-1 extents; the dedicated subpixel test now verifies the intended accepted case.

### Validation status

- GAMEPAD CORE V6 and SMOKE FIRST passed on run 47517004107 before the full GATE-A job stopped at the checkout manifest mismatch.
- Run 47517166279 GAMEPAD CORE failed on the now-obsolete negative assertion for Q16-1 dimensions; the failure was reproduced from its log and the assertion removed. The RS composed route test itself had passed earlier in that same job.
- The corrected source/test combination at HEAD `cabb5bc079d6386aa8064f9f41c473d637bda524` awaits the newest workflow verification. Do not claim XEX2 build, Xenia, or physical console success from host-only tests.

### Resume point

Inspect latest Fast Track workflow run after the REV.37 journal commit. Require the complete controller host/analyzer/sanitizer suite and GATE-A host suite to pass. If GATE-A still stops at the public proprietary-archive check, retain `ARHIVE/` untouched and record that XEX2 build did not execute. Preview cursor remains diagnostic-only, with no native gameplay commit integration.


### Slice J CI addendum — run 47517312581

- GAMEPAD CORE V6: PASS — strict C17, GCC `-fanalyzer`, ASan and UBSan, including the RS→screen cursor→200×200 preview tile composition.
- SMOKE FIRST: PASS.
- GATE-A host suite: checkout manifest PASS (9 sparse-checkout blocks / 55 paths); controller, commands, MAP geometry, 80,400 tile map, groups, camera, queue, selection, render and other host tests passed. The step then stopped at `test_public_asset_exclusion.py` because proprietary multipart archives remain under `ARHIVE/`.
- GATE-A did not reach host static analysis, R101 or XEX2 build. No updated `main.c` XEX compilation, Xenia execution or physical-console test is proven by this run.
- Preserve `ARHIVE/`; do not weaken the public-asset check. Run 47517329178 on subsystem-journal commit `4e583c3520a856772dd712b82cb7a01ea8de59ba` completed with GAMEPAD CORE V6 PASS and SMOKE FIRST PASS. GATE-A failed at the same public asset exclusion after host tests; XEX2 and downstream Xenia/release jobs did not execute.
