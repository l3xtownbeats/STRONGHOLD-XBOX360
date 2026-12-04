#include "gamepad_state.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    StrongholdGamepadState state = {0};
    StrongholdGamepadSample sample = {0};

    /* LS pans the camera; RS moves the focus cursor. */
    state.cursor_x_fp = 640 * 65536;
    state.cursor_y_fp = 360 * 65536;
    sample.left_x = 32767;
    sample.right_y = 32767;
    sample.buttons = STRONGHOLD_PAD_A | STRONGHOLD_PAD_DPAD_UP;
    sample.right_trigger = 255;
    stronghold_gamepad_update(
        &state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.camera_x_fp == 65536);
    assert(state.camera_y_fp == 0);
    assert(state.cursor_x_fp == 640 * 65536);
    assert(state.cursor_y_fp == 359 * 65536);
    assert((state.pressed & STRONGHOLD_PAD_A) != 0u);
    assert((state.pressed & STRONGHOLD_PAD_DPAD_UP) != 0u);
    assert((state.pressed & STRONGHOLD_PAD_RT) != 0u);
    assert(state.focus_axis_y_q1000 == -1000);

    /* 12% / 8% radial deadzones reject small stick drift. */
    sample.left_x = 3000;
    sample.left_y = 0;
    sample.right_x = 2000;
    sample.right_y = 0;
    sample.buttons = 0u;
    sample.right_trigger = 0u;
    stronghold_gamepad_update(
        &state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.camera_x_fp == 65536);
    assert(state.cursor_x_fp == 640 * 65536);
    assert((state.released & STRONGHOLD_PAD_A) != 0u);
    assert((state.released & STRONGHOLD_PAD_RT) != 0u);

    /* LT + LS-Y becomes fine zoom; it no longer moves camera vertically. */
    sample.left_x = 0;
    sample.left_y = 32767;
    sample.right_x = 0;
    sample.right_y = 0;
    sample.left_trigger = 255;
    stronghold_gamepad_update(
        &state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.camera_y_fp == 0);
    assert(state.zoom_axis_y_q1000 == 1000);
    assert((state.pressed & STRONGHOLD_PAD_LT) != 0u);

    /* Bumpers accelerate camera by 1.3x except in SQUAD/MENU. */
    sample.left_trigger = 0u;
    sample.left_y = 0;
    sample.left_x = 32767;
    sample.buttons = STRONGHOLD_PAD_LB;
    stronghold_gamepad_set_mode(&state, STRONGHOLD_CONTROL_IDLE);
    const int32_t before_idle = state.camera_x_fp;
    stronghold_gamepad_update(
        &state, &sample, 1280u, 720u, 65536, 1000, 10 * 65536, 10 * 65536);
    const int32_t idle_delta = state.camera_x_fp - before_idle;
    sample.buttons = 0u;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
                              65536, 1000, 10 * 65536, 10 * 65536);
    sample.buttons = STRONGHOLD_PAD_LB;
    stronghold_gamepad_set_mode(&state, STRONGHOLD_CONTROL_SQUAD);
    const int32_t before_squad = state.camera_x_fp;
    stronghold_gamepad_update(
        &state, &sample, 1280u, 720u, 65536, 1000, 10 * 65536, 10 * 65536);
    const int32_t squad_delta = state.camera_x_fp - before_squad;
    assert(idle_delta == 1300);
    assert(squad_delta == 1000);

    /* MENU must not keep moving the camera or the gameplay focus cursor. */
    stronghold_gamepad_set_mode(&state, STRONGHOLD_CONTROL_MENU);
    sample.buttons = 0u;
    sample.left_x = 32767;
    sample.right_y = 32767;
    const int32_t menu_camera_x = state.camera_x_fp;
    const int32_t menu_focus_y = state.cursor_y_fp;
    stronghold_gamepad_update(
        &state, &sample, 1280u, 720u, 65536, 1000, 10 * 65536, 10 * 65536);
    assert(state.camera_x_fp == menu_camera_x);
    assert(state.cursor_y_fp == menu_focus_y);
    assert(state.camera_axis_x_q1000 == 0);
    assert(state.focus_axis_y_q1000 == 0);

    puts("PASS: LS camera, RS focus, radial deadzones, LT fine zoom, contextual boost and menu isolation");
    return 0;
}
