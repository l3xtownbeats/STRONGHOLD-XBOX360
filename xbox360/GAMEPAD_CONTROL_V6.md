# Native Gamepad Control V6

This revision corrects the existing C17 controller modules in-place. It does not add a parallel C++ controller and does not replace Stronghold simulation systems.

## Files

- `gamepad_state.h/.c`: raw normalized pad sample, radial deadzones, camera/focus axes and two-frame press-event buffer.
- `pad_commands.h/.c`: explicit context router for IDLE, BUILD, SQUAD, TEMPLATE, MENU, PAUSE and SETTINGS.
- `tests/test_gamepad_state.c`: axis ownership, radial deadzones, focus direction and edge buffer.
- `tests/test_pad_commands.c`: categories, templates, squad groups, context switching, LT, menus, B double-tap and conflict rejection.

## Input semantics

- Left stick: camera, 12% radial deadzone, cubic response.
- Right stick: focus cursor, 8% radial deadzone, linear response.
- Stick-up moves the focus cursor toward smaller screen Y; camera Y retains the existing camera-coordinate convention.
- D-pad in gameplay selects the four construction categories. In SQUAD it selects an abstract unit-type slot for a host catalogue to resolve.
- Y toggles BUILD/SQUAD immediately; it is not a timed radial menu.
- X opens a category-specific template preview. TEMPLATE returns to BUILD only after the native build transaction callback reports success.
- LB/RB change group in SQUAD; outside SQUAD they request camera speed boost through `output.camera_boost`.
- LT short tap cycles zoom outside SQUAD and toggles Patrol/Hold inside SQUAD. LT hold plus LS-Y requests fine zoom.
- RT requests Attack in SQUAD and next building in BUILD.
- B cancels; two clean B presses within 12 fixed frames request universal reset. Mixed inputs do not arm/reset.
- Back/Start are global screen transitions; menu D-pad is accepted only when one direction is pressed.

## Correct LT update order

LT fine zoom uses LS-Y. The host must avoid applying the same LS-Y sample to both zoom and camera movement.

Before advancing camera movement, call:

```c
const bool zoom_owns_left_y =
    stronghold_pad_commands_will_consume_left_y(
        &commands, simulation_frame, &sample);

stronghold_gamepad_update_masked(
    &pad_state, &sample, viewport_width, viewport_height,
    cursor_speed_fp, camera_speed_fp,
    camera_max_x_fp, camera_max_y_fp,
    zoom_owns_left_y);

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

## Verification boundary

Host C17 Release and ASan/UBSan tests were run locally for the V6 controller slice. The current game `main.c` remains an incremental asset/MAP renderer diagnostic scaffold; these modules are not yet wired into a playable RTS simulation loop. XDK/Xenia runtime behavior and physical FreeBoot hardware acceptance must be recorded separately from host CI.
