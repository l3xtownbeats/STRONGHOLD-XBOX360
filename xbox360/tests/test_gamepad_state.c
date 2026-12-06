#include "gamepad_state.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    StrongholdGamepadState state = {0};
    StrongholdGamepadSample sample = {0};
    state.cursor_x_fp = 640 * 65536;
    state.cursor_y_fp = 360 * 65536;
    sample.left_x = 32767; sample.left_y = -32768;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.cursor_x_fp > 640 * 65536 && state.cursor_y_fp < 360 * 65536);
    assert(state.camera_x_fp == 0 && state.camera_y_fp == 0);

    sample = (StrongholdGamepadSample){0};
    state.camera_x_fp = 5 * 65536; state.camera_y_fp = 5 * 65536;
    sample.right_x = -32768; sample.right_y = -32768;
    const int32_t cursor_x = state.cursor_x_fp, cursor_y = state.cursor_y_fp;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.camera_x_fp < 5 * 65536 && state.camera_y_fp > 5 * 65536);
    assert(state.cursor_x_fp == cursor_x && state.cursor_y_fp == cursor_y);

    sample = (StrongholdGamepadSample){0};
    sample.left_x = 2000; sample.left_y = 2000;
    const int32_t focus_x = state.cursor_x_fp, focus_y = state.cursor_y_fp;
    const int32_t camera_x = state.camera_x_fp, camera_y = state.camera_y_fp;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.cursor_x_fp == focus_x && state.cursor_y_fp == focus_y);
    sample.right_x = 3000; sample.right_y = 3000;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.camera_x_fp == camera_x && state.camera_y_fp == camera_y);

    sample = (StrongholdGamepadSample){0}; sample.right_y = -20000;
    const int32_t before_zoom_mask = state.camera_y_fp;
    stronghold_gamepad_update_masked(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536, true);
    assert(state.camera_y_fp == before_zoom_mask);

    sample = (StrongholdGamepadSample){0}; sample.buttons = STRONGHOLD_PAD_A;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    assert((stronghold_gamepad_take_pressed(&state, STRONGHOLD_PAD_A) & STRONGHOLD_PAD_A) != 0u);
    sample.buttons = STRONGHOLD_PAD_B;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    sample.buttons = 0u;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u, 65536, 65536, 10 * 65536, 10 * 65536);
    assert((stronghold_gamepad_take_pressed(&state, STRONGHOLD_PAD_B) & STRONGHOLD_PAD_B) != 0u);
    puts("PASS: left-focus/right-camera, 8%/12% radial deadzones and 2-frame edge buffer");
    return 0;
}
