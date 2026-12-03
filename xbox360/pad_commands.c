#include "pad_commands.h"

#include <stddef.h>

enum {
    DOUBLE_TAP_MS = 300u,
    SQUAD_HOLD_MS = 450u,
    RADIAL_HOLD_MS = 250u
};

static const uint32_t squad_buttons[4] = {
    STRONGHOLD_PAD_DPAD_UP,
    STRONGHOLD_PAD_DPAD_RIGHT,
    STRONGHOLD_PAD_DPAD_DOWN,
    STRONGHOLD_PAD_DPAD_LEFT
};

void stronghold_pad_commands_update(
    StrongholdPadCommands *commands,
    const StrongholdGamepadState *pad,
    uint32_t now_ms,
    uint32_t selected_unit_count,
    StrongholdPadCommandOutput *output)
{
    if (output == NULL)
        return;
    output->actions = 0u;
    output->squad_slot = 0u;
    if (commands == NULL || pad == NULL)
        return;

    if ((pad->pressed & STRONGHOLD_PAD_A) != 0u) {
        output->actions |= STRONGHOLD_ACTION_CONFIRM;
        if (commands->a_seen &&
            (uint32_t)(now_ms - commands->last_a_ms) <= DOUBLE_TAP_MS)
            output->actions |= STRONGHOLD_ACTION_SELECT_TYPE;
        commands->last_a_ms = now_ms;
        commands->a_seen = true;
    }

    if ((pad->held & STRONGHOLD_PAD_Y) != 0u &&
        (pad->held & STRONGHOLD_PAD_LB) != 0u) {
        commands->radial_open = true;
        output->actions |= STRONGHOLD_ACTION_RADIAL_OPEN;
    } else {
        commands->radial_open = false;
    }

    for (uint8_t slot = 0u; slot < 4u; ++slot) {
        const uint32_t button = squad_buttons[slot];
        const bool held = (pad->held & button) != 0u;
        if ((pad->pressed & button) != 0u) {
            commands->dpad_held[slot] = true;
            commands->dpad_assigned[slot] = false;
            commands->dpad_down_ms[slot] = now_ms;
        }

        if (held && commands->dpad_held[slot] &&
            !commands->dpad_assigned[slot] &&
            (uint32_t)(now_ms - commands->dpad_down_ms[slot]) >= SQUAD_HOLD_MS) {
            commands->dpad_assigned[slot] = true;
            if (selected_unit_count != 0u) {
                output->actions |= STRONGHOLD_ACTION_SQUAD_ASSIGN;
                output->squad_slot = (uint8_t)(slot + 1u);
            }
        }

        if ((pad->released & button) != 0u) {
            if (commands->dpad_held[slot] &&
                !commands->dpad_assigned[slot] &&
                (uint32_t)(now_ms - commands->dpad_down_ms[slot]) < SQUAD_HOLD_MS) {
                output->actions |= STRONGHOLD_ACTION_SQUAD_SELECT;
                output->squad_slot = (uint8_t)(slot + 1u);
            }
            commands->dpad_held[slot] = false;
            commands->dpad_assigned[slot] = false;
        }
    }

    if (output->squad_slot != 0u)
        commands->squad_slot = output->squad_slot;
}
