#include "gamepad_state.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    StrongholdGamepadState state = {0};
    StrongholdGamepadSample sample = {
        .left_x = 32767,
        .left_y = -32768,
        .right_x = -32768,
        .right_y = 32767,
        .buttons = STRONGHOLD_PAD_A | STRONGHOLD_PAD_DPAD_UP,
        .left_trigger = 0,
        .right_trigger = 255
    };

    stronghold_gamepad_update(
        &state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.cursor_x_fp == 65536);
    assert(state.cursor_y_fp == 0);
    assert(state.camera_x_fp == 0);
    assert(state.camera_y_fp == 65536);
    assert((state.pressed & STRONGHOLD_PAD_A) != 0u);
    assert((state.pressed & STRONGHOLD_PAD_DPAD_UP) != 0u);
    assert((state.pressed & STRONGHOLD_PAD_RT) != 0u);

    stronghold_gamepad_update(
        &state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.pressed == 0u);
    assert((state.held & STRONGHOLD_PAD_A) != 0u);

    sample.left_x = 4000;
    sample.left_y = 4000;
    sample.right_x = 4000;
    sample.right_y = 4000;
    sample.buttons = 0u;
    sample.right_trigger = 0u;
    stronghold_gamepad_update(
        &state, &sample, 1280u, 720u,
        65536, 65536, 10 * 65536, 10 * 65536);
    assert(state.pressed == 0u);
    assert((state.released & STRONGHOLD_PAD_A) != 0u);
    assert((state.released & STRONGHOLD_PAD_RT) != 0u);

    sample.left_x = 32767;
    sample.left_y = 32767;
    sample.right_x = 32767;
    sample.right_y = 32767;
    stronghold_gamepad_update(
        &state, &sample, 1280u, 720u,
        2000 * 65536, 100 * 65536, 2 * 65536, 2 * 65536);
    assert(state.cursor_x_fp == 1279 * 65536);
    assert(state.cursor_y_fp == 719 * 65536);
    assert(state.camera_x_fp == 2 * 65536);
    assert(state.camera_y_fp == 2 * 65536);
    puts("PASS: native cursor, camera, deadzone/expo, and button edges");
    return 0;
}
