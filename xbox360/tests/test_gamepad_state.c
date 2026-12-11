#include "gamepad_state.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    StrongholdGamepadState state = {0};
    StrongholdGamepadSample sample = {0};
    state.cursor_x_fp = 640 * 65536;
    state.cursor_y_fp = 360 * 65536;
    sample.left_x = 32767; sample.left_y = 32767;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.cursor_x_fp > 640 * 65536 && state.cursor_y_fp < 360 * 65536);
    assert(state.camera_x_fp == 0 && state.camera_y_fp == 0);

    sample = (StrongholdGamepadSample){0};
    state.camera_x_fp = 5 * 65536; state.camera_y_fp = 5 * 65536;
    sample.right_x = -32768; sample.right_y = -32768;
    const int32_t cursor_x = state.cursor_x_fp, cursor_y = state.cursor_y_fp;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.camera_x_fp < 5 * 65536 && state.camera_y_fp > 5 * 65536);
    assert(state.camera_axis_x_q1000 < 0 && state.camera_axis_y_q1000 < 0);
    assert(state.cursor_x_fp == cursor_x && state.cursor_y_fp == cursor_y);

    sample = (StrongholdGamepadSample){0};
    sample.left_x = 1500; sample.left_y = 1500;
    const int32_t focus_x = state.cursor_x_fp, focus_y = state.cursor_y_fp;
    const int32_t camera_x = state.camera_x_fp, camera_y = state.camera_y_fp;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.cursor_x_fp == focus_x && state.cursor_y_fp == focus_y);
    sample.right_x = 2500; sample.right_y = 2500;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.camera_x_fp == camera_x && state.camera_y_fp == camera_y);
    assert(state.camera_axis_x_q1000 == 0 && state.camera_axis_y_q1000 == 0);

    sample = (StrongholdGamepadSample){0}; sample.right_y = -20000;
    const int32_t before_zoom_mask = state.camera_y_fp;
    stronghold_gamepad_update_masked(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536, true);
    assert(state.camera_y_fp == before_zoom_mask);
    assert(state.camera_axis_y_q1000 == 0);

    sample = (StrongholdGamepadSample){0}; sample.buttons = STRONGHOLD_PAD_A;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    assert((stronghold_gamepad_take_pressed(&state, STRONGHOLD_PAD_A) & STRONGHOLD_PAD_A) != 0u);
    sample.buttons = STRONGHOLD_PAD_B;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    sample.buttons = 0u;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    assert((stronghold_gamepad_take_pressed(&state, STRONGHOLD_PAD_B) & STRONGHOLD_PAD_B) != 0u);
    /* Stronghold PC-style edge scrolling: push the pointer to the right
     * edge and keep pushing; the pointer stays pinned while the map moves. */
    state = (StrongholdGamepadState){0};
    state.cursor_x_fp = 1276 * 65536;
    state.cursor_y_fp = 360 * 65536;
    sample = (StrongholdGamepadSample){0};
    sample.left_x = 32767;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        4 * 65536, 4 * 65536, 100 * 65536, 100 * 65536);
    assert(state.cursor_x_fp == 1279 * 65536);
    assert(state.camera_x_fp > 0);
    const int32_t camera_after_right_edge = state.camera_x_fp;
    sample.left_x = -32768;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        4 * 65536, 4 * 65536, 100 * 65536, 100 * 65536);
    assert(state.camera_x_fp == camera_after_right_edge);

    /* The same smooth edge-scroll rule applies vertically. */
    state.cursor_y_fp = 1 * 65536;
    state.camera_y_fp = 50 * 65536;
    sample = (StrongholdGamepadSample){0};
    sample.left_y = 32767; /* XInput positive Y = stick up. */
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        4 * 65536, 4 * 65536, 100 * 65536, 100 * 65536);
    assert(state.cursor_y_fp == 0);
    assert(state.camera_y_fp < 50 * 65536);

    /* Down must move the cursor to the bottom edge and scroll the map down. */
    state.cursor_y_fp = 716 * 65536;
    state.camera_y_fp = 50 * 65536;
    sample.left_y = -32768;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        4 * 65536, 4 * 65536, 100 * 65536, 100 * 65536);
    assert(state.cursor_y_fp == 719 * 65536);
    assert(state.camera_y_fp > 50 * 65536);

    /* Profile tuning remains independent per stick and inversion is explicit. */
    state = (StrongholdGamepadState){0};
    state.cursor_y_fp = 360 * 65536;
    sample = (StrongholdGamepadSample){0};
    sample.left_y = 32767;
    stronghold_gamepad_update_tuned(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536,
        20u, 20u, true, true, false);
    assert(state.cursor_y_fp > 360 * 65536);
    assert(state.camera_y_fp == 0);
    sample = (StrongholdGamepadSample){0};
    sample.right_y = 32767;
    stronghold_gamepad_update_tuned(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536,
        20u, 20u, false, true, false);
    assert(state.camera_y_fp > 0);
    assert(state.camera_axis_y_q1000 < 0);

    puts("PASS: mouse-style cursor, edge-scroll, independent camera, profile deadzones and inversion");
    return 0;
}
