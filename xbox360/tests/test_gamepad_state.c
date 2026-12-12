#include "gamepad_state.h"
#include <assert.h>
#include <stdio.h>

#define CURSOR_FAST_FP ((int32_t)(((int64_t)PAD_V_FAST * 65536) / 60))
#define CAMERA_SPEED_FP (4 * 65536)
#define CAMERA_LIMIT_FP (1000 * 65536)

int main(void)
{
    StrongholdGamepadState state = {0};
    StrongholdGamepadSample sample = {0};
    const int32_t center_x = 640 * 65536;
    const int32_t center_y = 360 * 65536;

    /* LS at the 35% threshold selects the slow precision speed (240 px/s). */
    state.cursor_x_fp = center_x;
    state.cursor_y_fp = center_y;
    sample.left_x = (int16_t)((32767 * 35) / 100);
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    assert(state.cursor_x_fp - center_x == 4 * 65536);
    assert(state.cursor_y_fp == center_y);
    assert(state.camera_x_fp == 0 && state.camera_y_fp == 0);

    /* Full LS deflection reaches 1800 px/s (30 pixels per 60 Hz frame). */
    state.cursor_x_fp = center_x;
    sample = (StrongholdGamepadSample){0};
    sample.left_x = 32767;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    assert(state.cursor_x_fp - center_x == 30 * 65536);

    /* LB held applies the 3x cursor speed multiplier, without camera boost. */
    state.cursor_x_fp = center_x;
    sample.buttons = STRONGHOLD_PAD_LB;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    assert(state.cursor_x_fp - center_x == 90 * 65536);
    assert(state.camera_x_fp == 0);

    /* RS pans camera; it never moves the pointer. */
    state.cursor_x_fp = center_x;
    state.cursor_y_fp = center_y;
    sample = (StrongholdGamepadSample){0};
    sample.right_x = 32767;
    const int32_t camera_before_x = state.camera_x_fp;
    const int32_t camera_before_y = state.camera_y_fp;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    assert(state.camera_x_fp - camera_before_x == 4 * 65536);
    assert(state.camera_y_fp == camera_before_y);
    assert(state.cursor_x_fp == center_x && state.cursor_y_fp == center_y);

    sample = (StrongholdGamepadSample){0};
    sample.right_y = 32767;
    /* Keep room above the zero clamp so the expected upward pan is observable. */
    state.camera_y_fp = 10 * 65536;
    const int32_t camera_y_before = state.camera_y_fp;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    assert(state.camera_y_fp - camera_y_before == -4 * 65536);
    assert(state.cursor_x_fp == center_x && state.cursor_y_fp == center_y);

    /* LS up moves the pointer up; the legacy RS-Y zoom mask has no effect. */
    sample = (StrongholdGamepadSample){0};
    sample.left_y = 32767;
    const int32_t y_before = state.cursor_y_fp;
    const int32_t camera_y_after_pan = state.camera_y_fp;
    stronghold_gamepad_update_masked(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP, true);
    assert(state.cursor_y_fp < y_before);
    assert(state.camera_y_fp == camera_y_after_pan);

    /* Stronghold-style edge-scroll is driven by LS when the pointer hits an edge. */
    state = (StrongholdGamepadState){0};
    state.cursor_x_fp = 1276 * 65536;
    state.cursor_y_fp = center_y;
    sample = (StrongholdGamepadSample){0};
    sample.left_x = 32767;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    assert(state.cursor_x_fp == 1279 * 65536);
    assert(state.camera_x_fp > 0);

    /* Radial LS/RS deadzones reject small noise. */
    state = (StrongholdGamepadState){0};
    state.cursor_x_fp = center_x;
    state.cursor_y_fp = center_y;
    sample = (StrongholdGamepadSample){0};
    sample.left_x = 1000; sample.left_y = 1000;
    sample.right_x = 1000; sample.right_y = 1000;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    assert(state.cursor_x_fp == center_x && state.cursor_y_fp == center_y);
    assert(state.camera_x_fp == 0 && state.camera_y_fp == 0);

    /* Button edges remain buffered through the next input frame. */
    sample = (StrongholdGamepadSample){0};
    sample.buttons = STRONGHOLD_PAD_A;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    assert((stronghold_gamepad_take_pressed(&state, STRONGHOLD_PAD_A) &
        STRONGHOLD_PAD_A) != 0u);
    sample.buttons = STRONGHOLD_PAD_B;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    sample.buttons = 0u;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    assert((stronghold_gamepad_take_pressed(&state, STRONGHOLD_PAD_B) &
        STRONGHOLD_PAD_B) != 0u);

    puts("PASS: LS cursor, 35% precision/1800 px-s flick, LB x3, RS camera and edge-scroll");
    return 0;
}
