#include "sh_radial_menu.h"

#include <assert.h>
#include <stdio.h>

static void update(
    sh_radial_state_t *menu,
    StrongholdGamepadState *pad,
    StrongholdGamepadSample *sample,
    sh_radial_output_t *output)
{
    sh_radial_update(menu, pad, sample, output);
    pad->pressed = 0u;
}

static void press(
    sh_radial_state_t *menu,
    StrongholdGamepadState *pad,
    StrongholdGamepadSample *sample,
    uint32_t button,
    sh_radial_output_t *output)
{
    pad->pressed = button;
    update(menu, pad, sample, output);
}

static void neutral_stick(
    sh_radial_state_t *menu,
    StrongholdGamepadState *pad,
    StrongholdGamepadSample *sample,
    sh_radial_output_t *output)
{
    sample->left_x = 0;
    update(menu, pad, sample, output);
}

static void step_right(
    sh_radial_state_t *menu,
    StrongholdGamepadState *pad,
    StrongholdGamepadSample *sample,
    sh_radial_output_t *output)
{
    neutral_stick(menu, pad, sample, output);
    sample->left_x = 20000;
    update(menu, pad, sample, output);
}

static void step_left(
    sh_radial_state_t *menu,
    StrongholdGamepadState *pad,
    StrongholdGamepadSample *sample,
    sh_radial_output_t *output)
{
    neutral_stick(menu, pad, sample, output);
    sample->left_x = -20000;
    update(menu, pad, sample, output);
}

int main(void)
{
    sh_radial_state_t menu;
    StrongholdGamepadState pad = {0};
    StrongholdGamepadSample sample = {0};
    sh_radial_output_t output;
    sh_build_type_t confirmed = SH_BUILD_BARRACKS;

    puts("Running radial build menu tests...");

    sh_radial_init(&menu);
    assert(!sh_radial_is_active(&menu));
    assert(sh_radial_get_selected_index(&menu) == 0);
    assert(sh_radial_get_selected_item(&menu) == SH_BUILD_BARRACKS);
    puts("PASS: initialization and fixed item order");

    press(&menu, &pad, &sample, STRONGHOLD_PAD_Y, &output);
    assert(output.opened && output.active);
    assert(sh_radial_is_active(&menu));
    assert(sh_radial_get_selected_index(&menu) == 0);
    puts("PASS: Y opens and resets selection");

    /* One held stick position must not advance on every rendered frame. */
    sample.left_x = 20000;
    update(&menu, &pad, &sample, &output);
    assert(sh_radial_get_selected_index(&menu) == 1);
    for (unsigned i = 0u; i < 8u; ++i)
        update(&menu, &pad, &sample, &output);
    assert(sh_radial_get_selected_index(&menu) == 1);
    puts("PASS: immediate right step and repeat delay");

    /* Releasing to center re-arms a new directional step. */
    step_right(&menu, &pad, &sample, &output);
    assert(sh_radial_get_selected_index(&menu) == 2);
    step_right(&menu, &pad, &sample, &output);
    assert(sh_radial_get_selected_index(&menu) == 3);
    step_right(&menu, &pad, &sample, &output);
    assert(sh_radial_get_selected_index(&menu) == 0);
    puts("PASS: right navigation and wraparound");

    step_left(&menu, &pad, &sample, &output);
    assert(sh_radial_get_selected_index(&menu) == 3);
    assert(sh_radial_get_selected_item(&menu) == SH_BUILD_WALL);
    puts("PASS: left navigation and wraparound");

    press(&menu, &pad, &sample, STRONGHOLD_PAD_A, &output);
    assert(output.confirmed && output.closed && !output.active);
    assert(!sh_radial_is_active(&menu));
    assert(sh_radial_take_confirmed(&menu, &confirmed));
    assert(confirmed == SH_BUILD_WALL);
    assert(!sh_radial_take_confirmed(&menu, &confirmed));
    puts("PASS: A confirms once and returns the selected item");

    press(&menu, &pad, &sample, STRONGHOLD_PAD_Y, &output);
    assert(output.opened && sh_radial_is_active(&menu));
    press(&menu, &pad, &sample, STRONGHOLD_PAD_B, &output);
    assert(output.cancelled && output.closed && !output.active);
    assert(!sh_radial_take_confirmed(&menu, &confirmed));
    puts("PASS: B cancels without confirming");

    press(&menu, &pad, &sample, STRONGHOLD_PAD_Y, &output);
    assert(sh_radial_is_active(&menu));
    press(&menu, &pad, &sample, STRONGHOLD_PAD_Y, &output);
    assert(output.closed && !sh_radial_is_active(&menu));
    puts("PASS: Y toggles menu closed");

    sh_radial_init(&menu);
    pad = (StrongholdGamepadState){0};
    sample = (StrongholdGamepadSample){0};
    press(&menu, &pad, &sample, STRONGHOLD_PAD_Y, &output);
    sample.left_x = SH_RADIAL_STICK_DEADZONE_RAW;
    update(&menu, &pad, &sample, &output);
    assert(sh_radial_get_selected_index(&menu) == 0);
    sample.left_x = SH_RADIAL_STICK_DEADZONE_RAW + 1;
    update(&menu, &pad, &sample, &output);
    assert(sh_radial_get_selected_index(&menu) == 1);
    puts("PASS: stick deadzone boundary");

    puts("ALL RADIAL MENU TESTS PASSED.");
    return 0;
}
