# Native Gamepad Control V6

This revision corrects the existing C17 controller modules in-place. It does not add a parallel C++ controller and does not replace Stronghold simulation systems.

## Files

- `gamepad_state.h/.c`: raw normalized pad sample, radial deadzones, camera/focus axes and two-frame press-event buffer.
- `pad_commands.h/.c`: explicit context router for IDLE, BUILD, SQUAD, TEMPLATE, MENU, PAUSE and SETTINGS.
- `tests/test_gamepad_state.c`: axis ownership, radial deadzones, focus direction and edge buffer.
- `tests/test_pad_commands.c`: categories, templates, squad groups, context switching, LT, menus, B double-tap and conflict rejection.

## Input semantics

- Left stick: focus cursor, 8% radial deadzone, linear response.
- Right stick: camera, 12% radial deadzone, cubic response.
- Stick-up moves the focus cursor toward smaller screen Y; camera Y retains the existing camera-coordinate convention.
- D-pad in gameplay selects the four construction categories. In SQUAD it selects an abstract unit-type slot for a host catalogue to resolve.
- Y toggles BUILD/SQUAD immediately; it is not a timed radial menu.
- X opens a category-specific template preview. TEMPLATE returns to BUILD only after the native build transaction callback reports success.
- LB/RB change group in SQUAD; outside SQUAD they request camera speed boost through `output.camera_boost`.
- LT short tap cycles zoom outside SQUAD and toggles Patrol/Hold inside SQUAD. LT hold plus RS-Y requests fine zoom.
- RT requests Attack in SQUAD and next building in BUILD.
- B cancels; two clean B presses within 12 fixed frames request universal reset. Mixed inputs do not arm/reset.
- Back/Start are global screen transitions; menu D-pad is accepted only when one direction is pressed.

## Correct LT update order

LT fine zoom uses RS-Y. The host must avoid applying the same RS-Y sample to both zoom and camera movement.

Before advancing camera movement, call:

```c
const bool zoom_owns_right_y =
    stronghold_pad_commands_will_consume_right_y(
        &commands, simulation_frame, &sample);

stronghold_gamepad_update_masked(
    &pad_state, &sample, viewport_width, viewport_height,
    cursor_speed_fp, camera_speed_fp,
    camera_max_x_fp, camera_max_y_fp,
    zoom_owns_right_y);

stronghold_pad_commands_update(
    &commands, &pad_state, simulation_frame,
    selected_unit_count, &sample, &command_output);
```

The pre-query uses the previous fixed-frame LT state; it is true only after the LT hold threshold and while LS-Y is outside its deadzone. The router then emits `STRONGHOLD_ACTION_ZOOM_FINE` and `zoom_axis_q1000`. Camera boost is exposed separately by `command_output.camera_boost`; the host applies the 1.3x multiplier to camera speed when that flag is true.

## Gameplay integration boundary

The router emits requests, not simulation results. The host must:

1. Resolve category/template identifiers through the real Stronghold building catalogue.
2. Send BUILD confirmation through the original full-footprint placement validator and atomic build/economy transaction.
3. Send SQUAD confirmation through the original order/path validator and command queue.
4. Call `stronghold_pad_commands_build_result(&commands, true)` only after the original build transaction commits.
5. Resolve the abstract `squad_type_slot` against the actual game's troop catalogue.
6. Draw UI feedback from the output context/category/group/zoom and detailed native validation result.

No guessed MAP terrain semantics, build IDs, resource costs, or unit order callbacks are introduced by this input module.

## Build and test

The repository Fast Track host-test job already compiles:

- `xbox360/gamepad_state.c + xbox360/tests/test_gamepad_state.c`
- `xbox360/gamepad_state.c + xbox360/pad_commands.c + xbox360/tests/test_pad_commands.c`

The workflow path filter now includes these source/header/test paths so pull requests changing controller behavior actually run the tests.

## K4 diagnostic integration

The standalone K4 Xenos diagnostic now consumes SDL3 controller samples through
the same `StrongholdGamepadSample`, `stronghold_gamepad_update_masked()` and
`stronghold_pad_commands_update()` path. It displays the context/category/group,
zoom preset, camera/focus coordinates and boost state, and records action edges
to XSDK plus the Nt* diagnostic log. K4 is linked to `gamepad_state.c`,
`pad_commands.c` and `camera.c` from `xbox360/CMakeLists.txt`.

The K4 page explicitly labels squad commands as input-only because the
diagnostic has no original RTS unit host attached. It does not attempt to build
a farm, issue a real order, or modify the Stronghold economy.

K4 now draws a white focus marker at the LS cursor and prints the current
Q16 zoom value. It explicitly labels the world validator as not attached, so
the diagnostic never implies a valid/invalid placement result from a fake map.

Host syntax validation uses test-only SDL3/XSDK declarations and strict
C17 `-Wall -Wextra -Werror -fsyntax-only`. This catches source/contract
mistakes but does not replace the pinned SDL-xenon/XSDK K4 XEX build or
Xenia/physical-console acceptance.

## V6 hardening rules

- Quick-cancel movement arbitration uses the same separate radial thresholds as movement:
  LS 8%, RS 12%. Focus movement above the RS threshold invalidates a pending
  double-B; the previous 12% threshold for both sticks was incorrect.
- LT state is suppressed across B/Back/Start/Y and menu-context transitions.
  A trigger held through pause/settings must be fully released before it can
  start a new zoom/patrol gesture. The pre-camera query also returns false
  while the gesture is suppressed, so RS-Y remains camera input.
- Squad stance is persistent and explicit in the command output:
  RT selects ATTACK; LT tap toggles PATROL/HOLD; A confirms the order using
  the selected stance. Exiting SQUAD or universal reset restores HOLD.
- K4 HUD/logs now print the squad stance (ATTACK, PATROL, or HOLD).

The isolated K4 build job uses cone-compatible sparse paths
(README.md, xbox360, tools/release); paths.yaml is checked against
all workflow sparse-checkout blocks as a single source of truth.

## Native XEX evidence and MAP focus projection

### K4 PowerPC/XDK build — verified on an earlier V6 branch revision

GitHub Actions run 47446216313, branch commit
`089265480dc0aa8ef4bf86b31bf1bbe2fa91664a`:

- Pinned C-only XSDK toolchain built and cached successfully.
- Pinned SDL-xenon revision built successfully.
- Only `StrongholdK4.xex` was built.
- XEX2 inspector reported:
  - file: `StrongholdK4.xex`
  - size: 2,322,432 bytes
  - Title ID: `0x53545250`
  - libraries: 2
  - sections: 3
- Diagnostic artifact: [Stronghold-K4-Diagnostic](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47446216313/artifacts/15901012660)
- Artifact ZIP digest: `sha256:0975a633baac24c6c6e1876b7a8efafd9f4177624f4b0e5948cb3e610b155cbc`

This proves a PowerPC/XSDK + SDL-xenon diagnostic XEX compile, not a
Xenia execution, physical-console boot, or playable RTS test. The K4 artifact
was built before the latest LT/stance and inverse-MAP-projection changes;
the current PR head needs a fresh K4 build before those latest changes are
declared part of a verified XEX.

### Inverse map projection for left-stick focus

Added `stronghold_map_unproject_pixel()` to `map_projection.h/.c`. It
inverts the existing isometric projection using 64-bit integer arithmetic
and deterministic nearest-cell rounding, then rejects coordinates outside
the serialized 80,400-cell MAP diamond described by `map_tiles.c`.

The inverse routine also rejects aliased output pointers and has an explicit half-cell tie-breaking regression (nearest cell, ties away from zero).

The regression in `test_map_projection_camera.c` round-trips all 80,400
serialized tiles through tile → screen pixel → tile, and checks outside-diamond,
zero-dimension and extreme-coordinate cases. This is a MAP-grid snapping
primitive, not a claim that the desired 32×32 world-unit scale or MAP terrain
semantics have been proven. Origin and half-tile dimensions still need to be
calibrated from the actual map render/game camera contract before using this
as the live build placement source.

Current PR head `532a91dc36c0ed4ad62b4caafd25337466e4458b` includes the
inverse-projection implementation and its regression. Fast Track run
`47447888220` is pending; no result is claimed for that newest head yet.

## Verification boundary

Host C17 Release and ASan/UBSan tests were run locally for the V6 controller slice. The current game `main.c` remains an incremental asset/MAP renderer diagnostic scaffold; these modules are not yet wired into a playable RTS simulation loop. XDK/Xenia runtime behavior and physical FreeBoot hardware acceptance must be recorded separately from host CI.


## Remote Fast Track evidence (2026-12-05)

- PR #36 head: `fff93fd786469162242f382d73fd74725d1a9a40`.
- Fast Track run `47444625336`: SMOKE FIRST PASS. GATE-A executed both controller executables with strict C17 flags and logged:
  - `PASS: left-camera/right-focus, radial deadzones and 2-frame edge buffer`
  - `PASS: contextual Stronghold pad routing, menu, squads, zoom, template and cancel`
- GATE-A later stopped at the pre-existing `tools/tests/test_public_asset_exclusion.py` check because it flags the public `ARHIVE/Stronghold HD*.rar` audit source archives. The same failure is present on base `main` commit `3b5e0d5243aa1e34af8f9196c2b583ddf82ab8f6` in Fast Track run `47442847081`; this controller PR does not modify `ARHIVE/`, `ARHIVE_LOCK.json` or CODEOWNERS.
- The archive gate is intentionally not bypassed here: do not delete, replace, whitelist, or alter protected source archives as part of controller work. Resolve the repository's public/private source-archive policy separately with owner review.
- Because GATE-A is fail-fast, pinned XSDK fetch/build and XEX2 build did not run in these two workflows. No XDK, Xenia gameplay, or physical-console PASS is claimed.
- Local standalone controller slice: C17 Release 2/2 and ASan/UBSan 2/2 passed. This supplements, but does not replace, repository Fast Track or hardware verification.

## Production input isolation

The production `StrongholdXbox360` target leaves `STRONGHOLD_DIAGNOSTIC_INPUT` undefined. Legacy asset-viewer shortcuts (Y/X/B layer switching, A recenter, Back-to-exit and LB+D-pad atlas paging) are confined to the Xenia diagnostic profile and dedicated viewer targets. In the production title, face buttons and D-pad belong to the V6 command router; Back is reserved for its pause request. The overlay labels that the RTS gameplay host is not yet attached, so command generation is not misrepresented as completed building or squad gameplay.
## 2026-12-06 mandate axis alignment (partial V7)

- Current primary C17 controller semantics now match the explicit stick ownership: left stick drives the focus cursor (8% radial deadzone, linear); right stick drives the camera (12% radial deadzone, cubic).
- Fine-zoom axis arbitration moved from LS-Y to RS-Y so camera movement and zoom cannot consume different sticks.
- K4 diagnostic and host regressions were updated. The rts_input.c prototype and trigger/Start/Back semantics remain legacy and are not yet declared mandate-compliant.
- This closes only the stick-axis ownership subtask. RT/LT mouse-button behavior, Start pause, Back quick commands, LB/RB panel semantics and a visible remap screen remain open.