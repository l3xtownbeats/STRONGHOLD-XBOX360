#include "gamepad_state.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    StrongholdGamepadState state = {0};
    StrongholdGamepadSample sample = {0};
    sample.left_x = 32767; sample.left_y = -32768;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.camera_x_fp > 0 && state.camera_y_fp > 0);
    assert(state.cursor_x_fp == 0 && state.cursor_y_fp == 0);
    sample = (StrongholdGamepadSample){0};
    sample.right_x = -32768; sample.right_y = -32768;
    state.cursor_y_fp = 360 * 65536;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.cursor_x_fp == 0 && state.cursor_y_fp < 360 * 65536);
    sample = (StrongholdGamepadSample){0};
    sample.left_x = 2000; sample.left_y = 2000;
    const int32_t camera_x = state.camera_x_fp, camera_y = state.camera_y_fp;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.camera_x_fp == camera_x && state.camera_y_fp == camera_y);
    sample = (StrongholdGamepadSample){0};
    sample.right_x = 1500; sample.right_y = 1500;
    const int32_t cursor_x = state.cursor_x_fp, cursor_y = state.cursor_y_fp;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.cursor_x_fp == cursor_x && state.cursor_y_fp == cursor_y);
    sample = (StrongholdGamepadSample){0};
    sample.left_y = -20000;
    const int32_t before_zoom_mask = state.camera_y_fp;
    stronghold_gamepad_update_masked(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536, true);
    assert(state.camera_y_fp == before_zoom_mask);
    sample = (StrongholdGamepadSample){0};
    sample.buttons = STRONGHOLD_PAD_A;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    assert((stronghold_gamepad_take_pressed(&state, STRONGHOLD_PAD_A) & STRONGHOLD_PAD_A) != 0u);
    sample.buttons = STRONGHOLD_PAD_B;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    sample.buttons = 0u;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    assert((stronghold_gamepad_take_pressed(&state, STRONGHOLD_PAD_B) & STRONGHOLD_PAD_B) != 0u);
    /* Halo Wars-style layout: LS controls pointer, RS controls camera. */
    state = (StrongholdGamepadState){0};
    sample = (StrongholdGamepadSample){0};
    sample.left_x = 32767; sample.left_y = -32768;
    stronghold_gamepad_update_layout(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536,
        STRONGHOLD_PAD_LAYOUT_HALO_WARS, false);
    assert(state.cursor_x_fp > 0 && state.cursor_y_fp == 0);
    assert(state.camera_x_fp == 0 && state.camera_y_fp == 0);
    /* R3 precision is a caller-selected lower speed; response curve softens
       mid-stick travel while retaining full-speed reach at the edge. */
    state = (StrongholdGamepadState){0};
    sample = (StrongholdGamepadSample){0};
    sample.left_x = 16000;
    stronghold_gamepad_update_layout(&state, &sample, 1280u, 720u,
        8 * 65536, 65536, 10 * 65536, 10 * 65536,
        STRONGHOLD_PAD_LAYOUT_HALO_WARS, false);
    const int32_t normal_step = state.cursor_x_fp;
    state = (StrongholdGamepadState){0};
    stronghold_gamepad_update_layout(&state, &sample, 1280u, 720u,
        2 * 65536, 65536, 10 * 65536, 10 * 65536,
        STRONGHOLD_PAD_LAYOUT_HALO_WARS, false);
    assert(state.cursor_x_fp > 0 && state.cursor_x_fp < normal_step);
    sample = (StrongholdGamepadSample){0};
    sample.right_x = 32767; sample.right_y = -32768;
    stronghold_gamepad_update_layout(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536,
        STRONGHOLD_PAD_LAYOUT_HALO_WARS, false);
    assert(state.camera_x_fp > 0 && state.camera_y_fp > 0);
    assert(state.cursor_x_fp > 0 && state.cursor_y_fp == 0);
    /* Fine zoom consumes camera RS-Y while leaving pointer LS-Y available. */
    sample = (StrongholdGamepadSample){0};
    sample.left_y = -20000; sample.right_y = -20000;
    state.cursor_y_fp = 360 * 65536;
    const int32_t cursor_before = state.cursor_y_fp;
    const int32_t camera_before = state.camera_y_fp;
    stronghold_gamepad_update_layout(&state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536,
        STRONGHOLD_PAD_LAYOUT_HALO_WARS, true);
    assert(state.cursor_y_fp < cursor_before);
    assert(state.camera_y_fp == camera_before);
    puts("PASS: classic and Halo Wars layouts, cursor/camera separation, deadzones and edge buffer");
    return 0;
}
