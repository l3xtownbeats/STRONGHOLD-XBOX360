#include "rts_input.h"

#include <assert.h>
#include <stdio.h>

static void test_left_stick_owns_focus_and_right_stick_owns_camera(void)
{
    StrongholdRtsInputState state;
    StrongholdRtsInputOutput output;
    StrongholdRtsPadSample sample = {0};

    stronghold_rts_input_init(
        &state, 100 * 65536, 100 * 65536,
        100 * 32 * 65536, 100 * 32 * 65536);
    state.mode = STRONGHOLD_RTS_BUILD;

    sample.left_x = 20000;
    stronghold_rts_input_update(
        &state, &sample, 16u, 4 * 65536, 8 * 65536, &output);
    assert(output.focus_active);
    assert(output.focus_dx_fp > 0);
    assert(output.camera_dx_fp == 0);
    assert(output.camera_dy_fp == 0);
    assert(state.camera_x_fp == 100 * 65536);
    assert(state.camera_y_fp == 100 * 65536);

    sample = (StrongholdRtsPadSample){0};
    sample.right_x = 20000;
    sample.right_y = -20000;
    const int32_t focus_x = state.focus_x_fp;
    const int32_t focus_y = state.focus_y_fp;
    stronghold_rts_input_update(
        &state, &sample, 16u, 4 * 65536, 8 * 65536, &output);
    assert(output.camera_dx_fp > 0);
    assert(output.camera_dy_fp > 0); /* same Y inversion as V6 */
    assert(output.focus_dx_fp == 0);
    assert(output.focus_dy_fp == 0);
    assert(state.focus_x_fp == focus_x);
    assert(state.focus_y_fp == focus_y);
}

static void test_radial_deadzones_match_v6_stick_contract(void)
{
    StrongholdRtsInputState state;
    StrongholdRtsInputOutput output;
    StrongholdRtsPadSample sample = {0};

    stronghold_rts_input_init(&state, 0, 0, 0, 0);
    state.mode = STRONGHOLD_RTS_BUILD;

    /* Each component is below 8%, but the radial magnitude exceeds 8%. */
    sample.left_x = 2000;
    sample.left_y = 2000;
    stronghold_rts_input_update(
        &state, &sample, 16u, 4 * 65536, 8 * 65536, &output);
    assert(output.focus_dx_fp > 0);
    assert(output.focus_dy_fp > 0);

    /* Each component exceeds 8%, but the radial magnitude remains below 12%. */
    sample = (StrongholdRtsPadSample){0};
    sample.right_x = 2500;
    sample.right_y = 2500;
    stronghold_rts_input_update(
        &state, &sample, 16u, 4 * 65536, 8 * 65536, &output);
    assert(output.camera_dx_fp == 0);
    assert(output.camera_dy_fp == 0);
}

static void test_right_stick_camera_remains_available_in_idle_mode(void)
{
    StrongholdRtsInputState state;
    StrongholdRtsInputOutput output;
    StrongholdRtsPadSample sample = {0};
    stronghold_rts_input_init(&state, 0, 0, 0, 0);
    sample.right_y = 20000;

    stronghold_rts_input_update(
        &state, &sample, 16u, 4 * 65536, 8 * 65536, &output);
    /* Positive raw Y pans toward decreasing world/screen Y, matching
     * gamepad_state.c's camera_y -= right_stick_y contract. */
    assert(output.camera_dy_fp < 0);
    assert(output.focus_active == false);
    assert(output.focus_dx_fp == 0);
    assert(output.focus_dy_fp == 0);
}

int main(void)
{
    test_left_stick_owns_focus_and_right_stick_owns_camera();
    test_radial_deadzones_match_v6_stick_contract();
    test_right_stick_camera_remains_available_in_idle_mode();
    puts("PASS: canonical RTS stick contract (LS=focus, RS=camera)");
    return 0;
}
