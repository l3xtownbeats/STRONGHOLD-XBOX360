#include "gamepad_state.h"
#include <assert.h>
#include <stdio.h>
static uint32_t reference_isqrt_u64(uint64_t value)
{
    uint64_t bit = (uint64_t)1u << 62, result = 0u;
    while (bit > value) bit >>= 2;
    while (bit != 0u) {
        if (value >= result + bit) {
            value -= result + bit;
            result = (result >> 1) + bit;
        } else result >>= 1;
        bit >>= 2;
    }
    return result > UINT32_MAX ? UINT32_MAX : (uint32_t)result;
}

static int32_t reference_shape_component(int16_t x, int16_t y,
    bool x_axis, uint32_t deadzone, bool cubic)
{
    const uint64_t mag2 = (uint64_t)((int64_t)x * x) +
        (uint64_t)((int64_t)y * y);
    const uint32_t magnitude = reference_isqrt_u64(mag2);
    const int32_t component = x_axis ? x : y;
    if (magnitude <= deadzone || component == 0) return 0;
    uint32_t scaled = ((magnitude - deadzone) * 1000u) / (32767u - deadzone);
    if (scaled > 1000u) scaled = 1000u;
    uint32_t response = scaled;
    if (cubic) {
        const uint64_t cube = (uint64_t)scaled * scaled * scaled;
        const uint32_t cubic_value = (uint32_t)(cube / 1000000u);
        response = (35u * scaled + 65u * cubic_value) / 100u;
    }
    int64_t shaped = ((int64_t)component * response) / magnitude;
    if (shaped > 1000) shaped = 1000;
    if (shaped < -1000) shaped = -1000;
    return (int32_t)shaped;
}

static void test_shared_magnitude_is_bit_exact(void)
{
    static const int16_t axes[] = {
        INT16_MIN, -30000, -24000, -12000, -3932, -2621, -1,
        0, 1, 2621, 3932, 12000, 24000, 30000, INT16_MAX
    };
    for (size_t xi = 0u; xi < sizeof axes / sizeof axes[0]; ++xi) {
        for (size_t yi = 0u; yi < sizeof axes / sizeof axes[0]; ++yi) {
            const int16_t x = axes[xi];
            const int16_t y = axes[yi];
            const int32_t left_x = reference_shape_component(x, y, true, 2621u, false);
            const int32_t left_y = -reference_shape_component(x, y, false, 2621u, false);
            const int32_t right_x = reference_shape_component(x, y, true, 3932u, true);
            const int32_t right_y = reference_shape_component(x, y, false, 3932u, true);
            StrongholdGamepadState state = {
                .cursor_x_fp = 640 * 65536,
                .cursor_y_fp = 360 * 65536,
                .camera_x_fp = 50 * 65536,
                .camera_y_fp = 50 * 65536
            };
            const StrongholdGamepadSample sample = {
                .left_x = x, .left_y = y, .right_x = x, .right_y = y
            };
            stronghold_gamepad_update(
                &state, &sample, 1280u, 720u, 65536, 65536,
                100 * 65536, 100 * 65536);
            assert(state.cursor_x_fp == 640 * 65536 +
                (int32_t)(((int64_t)left_x * 65536) / 1000));
            assert(state.cursor_y_fp == 360 * 65536 +
                (int32_t)(((int64_t)left_y * 65536) / 1000));
            assert(state.camera_x_fp == 50 * 65536 +
                (int32_t)(((int64_t)right_x * 65536) / 1000));
            assert(state.camera_y_fp == 50 * 65536 -
                (int32_t)(((int64_t)right_y * 65536) / 1000));
        }
    }
}

int main(void)
{
    test_shared_magnitude_is_bit_exact();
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

    puts("PASS: mouse-style cursor, 1/16 edge-scroll, direct RS camera, 8%/12% deadzones and 2-frame input buffer");
    return 0;
}
