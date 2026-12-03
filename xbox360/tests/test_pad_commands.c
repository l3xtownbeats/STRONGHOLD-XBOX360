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

    puts("PASS: A double-tap, four squads and timed radial menu");
    return 0;
}
