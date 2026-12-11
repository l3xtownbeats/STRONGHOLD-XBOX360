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

    /* 35% right-stick precision boundary = PAD_V_FINE (240 px/s). */
    state.cursor_x_fp = center_x;
    state.cursor_y_fp = center_y;
    sample.right_x = (int16_t)((32767 * 35) / 100);
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    const int32_t precision_delta = state.cursor_x_fp - center_x;
    assert(precision_delta >= 3 * 65536 && precision_delta <= 5 * 65536);
    assert(state.cursor_y_fp == center_y);
    assert(state.camera_x_fp == 0 && state.camera_y_fp == 0);

    /* Full RS deflection reaches PAD_V_FAST (1800 px/s = 30 px/frame). */
    state.cursor_x_fp = center_x;
    sample = (StrongholdGamepadSample){0};
    sample.right_x = 32767;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    assert(state.cursor_x_fp - center_x >= 29 * 65536);
    assert(state.cursor_x_fp - center_x <= 31 * 65536);

    /* LB held applies PAD_SNAP_MULT; its tap event is handled by pad_commands. */
    state.cursor_x_fp = center_x;
    sample.buttons = STRONGHOLD_PAD_LB;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    assert(state.cursor_x_fp - center_x >= 85 * 65536);
    assert(state.cursor_x_fp - center_x <= 91 * 65536);

    /* LS owns camera pan; it never moves the pointer. */
    state.cursor_x_fp = center_x;
    state.cursor_y_fp = center_y;
    sample = (StrongholdGamepadSample){0};
    sample.left_x = 32767;
    const int32_t camera_before = state.camera_x_fp;
    stronghold_gamepad_update(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP);
    assert(state.camera_x_fp > camera_before);
    assert(state.cursor_x_fp == center_x && state.cursor_y_fp == center_y);

    /* RS up moves the pointer up; the legacy zoom mask cannot consume pointer Y. */
    sample = (StrongholdGamepadSample){0};
    sample.right_y = 32767;
    const int32_t y_before = state.cursor_y_fp;
    const int32_t camera_y_before = state.camera_y_fp;
    stronghold_gamepad_update_masked(&state, &sample, 1280u, 720u,
        CURSOR_FAST_FP, CAMERA_SPEED_FP, CAMERA_LIMIT_FP, CAMERA_LIMIT_FP, true);
    assert(state.cursor_y_fp < y_before);
    assert(state.camera_y_fp == camera_y_before);

    /* Stronghold-style edge-scroll is driven by RS when the pointer hits an edge. */
    state = (StrongholdGamepadState){0};
    state.cursor_x_fp = 1276 * 65536;
    state.cursor_y_fp = center_y;
    sample = (StrongholdGamepadSample){0};
    sample.right_x = 32767;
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

    puts("PASS: RS pointer, 35% precision/1800 px-s flick, LB x3, LS camera and edge-scroll");
    return 0;
}
