#include "pad_commands.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    StrongholdPadCommands commands = {0};
    StrongholdGamepadState pad = {0};
    StrongholdPadCommandOutput out = {0};
    StrongholdGamepadSample pad_sample = {0};

    pad.pressed = STRONGHOLD_PAD_A;
    pad.held = STRONGHOLD_PAD_A;
    stronghold_pad_commands_update(&commands, &pad, 100u, 5u, &pad_sample, &out);
    assert(out.actions == STRONGHOLD_ACTION_CONFIRM);

    pad.pressed = 0u;
    pad.released = STRONGHOLD_PAD_A;
    pad.held = 0u;
    stronghold_pad_commands_update(&commands, &pad, 140u, 5u, &pad_sample, &out);
    assert(out.actions == 0u);

    pad.pressed = STRONGHOLD_PAD_A;
    pad.released = 0u;
    pad.held = STRONGHOLD_PAD_A;
    stronghold_pad_commands_update(&commands, &pad, 350u, 5u, &pad_sample, &out);
    assert((out.actions & STRONGHOLD_ACTION_SELECT_TYPE) != 0u);

    pad.pressed = STRONGHOLD_PAD_DPAD_UP;
    pad.held = STRONGHOLD_PAD_DPAD_UP;
    stronghold_pad_commands_update(&commands, &pad, 500u, 5u, &pad_sample, &out);
    assert(out.actions == 0u);

    pad.pressed = 0u;
    stronghold_pad_commands_update(&commands, &pad, 950u, 5u, &pad_sample, &out);
    assert(out.actions == STRONGHOLD_ACTION_SQUAD_ASSIGN);
    assert(out.squad_slot == 1u);

    pad.held = 0u;
    pad.released = STRONGHOLD_PAD_DPAD_UP;
    stronghold_pad_commands_update(&commands, &pad, 970u, 5u, &pad_sample, &out);
    assert(out.actions == 0u);

    pad.pressed = STRONGHOLD_PAD_DPAD_LEFT;
    pad.released = 0u;
    pad.held = STRONGHOLD_PAD_DPAD_LEFT;
    stronghold_pad_commands_update(&commands, &pad, 1000u, 5u, &pad_sample, &out);
    pad.pressed = 0u;
    pad.held = 0u;
    pad.released = STRONGHOLD_PAD_DPAD_LEFT;
    stronghold_pad_commands_update(&commands, &pad, 1200u, 5u, &pad_sample, &out);
    assert(out.actions == STRONGHOLD_ACTION_SQUAD_SELECT);
    assert(out.squad_slot == 4u);

    pad.pressed = STRONGHOLD_PAD_Y;
    pad.released = 0u;
    pad.held = STRONGHOLD_PAD_Y;
    stronghold_pad_commands_update(&commands, &pad, 1300u, 5u, &pad_sample, &out);
    assert(out.actions == 0u);
    pad.pressed = 0u;
    pad_sample.left_x = 20000;
    stronghold_pad_commands_update(&commands, &pad, 1550u, 5u, &pad_sample, &out);
    assert((out.actions & STRONGHOLD_ACTION_RADIAL_OPEN) != 0u);
    assert((out.actions & STRONGHOLD_ACTION_RADIAL_CHOICE) != 0u);
    assert(out.radial_choice == 3u);
    pad.released = STRONGHOLD_PAD_Y;
    pad.held = 0u;
    stronghold_pad_commands_update(&commands, &pad, 1560u, 5u, &pad_sample, &out);
    assert(out.actions == 0u);

    /* LT+A is a rectangle-selection command and must not leak CONFIRM. */
    pad.pressed = STRONGHOLD_PAD_A;
    pad.released = 0u;
    pad.held = STRONGHOLD_PAD_A | STRONGHOLD_PAD_LT;
    stronghold_pad_commands_update(&commands, &pad, 1600u, 5u, &pad_sample, &out);
    assert(out.actions == STRONGHOLD_ACTION_RECT_SELECT);

    /* RT rising edge cycles a focused/selected unit; no selection is a no-op. */
    pad.pressed = STRONGHOLD_PAD_RT;
    pad.held = STRONGHOLD_PAD_RT;
    stronghold_pad_commands_update(&commands, &pad, 1640u, 5u, &pad_sample, &out);
    assert(out.actions == STRONGHOLD_ACTION_CYCLE_UNIT);
    stronghold_pad_commands_update(&commands, &pad, 1680u, 0u, &pad_sample, &out);
    assert(out.actions == 0u);

    /* Continuous zoom is dead-zoned, signed, and reaches exact full scale. */
    pad.pressed = 0u;
    pad.held = 0u;
    pad_sample.right_y = 4000;
    stronghold_pad_commands_update(&commands, &pad, 1720u, 0u, &pad_sample, &out);
    assert(out.zoom_axis == 0);
    assert(out.actions == 0u);
    pad_sample.right_y = 32767;
    stronghold_pad_commands_update(&commands, &pad, 1760u, 0u, &pad_sample, &out);
    assert(out.zoom_axis == 1000);
    assert(out.actions == STRONGHOLD_ACTION_ZOOM);
    pad_sample.right_y = -32768;
    stronghold_pad_commands_update(&commands, &pad, 1800u, 0u, &pad_sample, &out);
    assert(out.zoom_axis == -1000);
    assert(out.actions == STRONGHOLD_ACTION_ZOOM);

    puts("PASS: LT+A, RT cycle, squads, radial menu and continuous dead-zoned zoom");
    return 0;
}
