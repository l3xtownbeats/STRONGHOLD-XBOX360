#include "pad_commands.h"

#include <stddef.h>

enum {
    DOUBLE_TAP_MS = 300u,
    SQUAD_HOLD_MS = 450u,
    RADIAL_HOLD_MS = 250u,
    ZOOM_DEADZONE = 5000
};

static const uint32_t squad_buttons[4] = {
    STRONGHOLD_PAD_DPAD_UP,
    STRONGHOLD_PAD_DPAD_RIGHT,
    STRONGHOLD_PAD_DPAD_DOWN,
    STRONGHOLD_PAD_DPAD_LEFT
};

static int16_t normalize_zoom_axis(int16_t raw_axis)
{
    const int32_t axis = raw_axis;
    const int32_t magnitude = axis < 0 ? -axis : axis;
    if (magnitude <= ZOOM_DEADZONE)
        return 0;

    const int32_t scaled =
        ((magnitude - ZOOM_DEADZONE) * 1000) / (32767 - ZOOM_DEADZONE);
    return (int16_t)(axis < 0 ? -scaled : scaled);
}

void stronghold_pad_commands_update(
    StrongholdPadCommands *commands,
    const StrongholdGamepadState *pad,
    uint32_t now_ms,
    uint32_t selected_unit_count,
    const StrongholdGamepadSample *sample,
    StrongholdPadCommandOutput *output)
{
    if (output == NULL)
        return;
    output->actions = 0u;
    output->squad_slot = 0u;
    output->radial_choice = 0u;
    output->zoom_axis = 0;
    if (commands == NULL || pad == NULL || sample == NULL)
        return;

    const bool left_trigger_held =
        (pad->held & STRONGHOLD_PAD_LT) != 0u || sample->left_trigger >= 30u;
    if ((pad->pressed & STRONGHOLD_PAD_A) != 0u) {
        if (left_trigger_held) {
            /* LT+A is a native RTS drag-selection gesture, not a confirm. */
            output->actions |= STRONGHOLD_ACTION_RECT_SELECT;
            commands->a_seen = false;
        } else {
            output->actions |= STRONGHOLD_ACTION_CONFIRM;
            if (commands->a_seen &&
                (uint32_t)(now_ms - commands->last_a_ms) <= DOUBLE_TAP_MS)
                output->actions |= STRONGHOLD_ACTION_SELECT_TYPE;
            commands->last_a_ms = now_ms;
            commands->a_seen = true;
        }
    }

    /* RT advances the focused/selected unit command target on a rising edge. */
    if ((pad->pressed & STRONGHOLD_PAD_RT) != 0u && selected_unit_count != 0u)
        output->actions |= STRONGHOLD_ACTION_CYCLE_UNIT;

    /* Right-stick vertical axis gives continuous, dead-zoned camera zoom. */
    output->zoom_axis = normalize_zoom_axis(sample->right_y);
    if (output->zoom_axis != 0)
        output->actions |= STRONGHOLD_ACTION_ZOOM;

    if ((pad->pressed & STRONGHOLD_PAD_Y) != 0u) {
        commands->y_held = true;
        commands->y_down_ms = now_ms;
    }
    if ((pad->released & STRONGHOLD_PAD_Y) != 0u)
        commands->y_held = false;

    commands->radial_open =
        commands->y_held && (pad->held & STRONGHOLD_PAD_Y) != 0u &&
        (uint32_t)(now_ms - commands->y_down_ms) >= RADIAL_HOLD_MS;
    if (commands->radial_open) {
        output->actions |= STRONGHOLD_ACTION_RADIAL_OPEN;
        const int32_t x = sample->left_x;
        const int32_t y = sample->left_y;
        const int32_t ax = x < 0 ? -x : x;
        const int32_t ay = y < 0 ? -y : y;
        if (ax >= 12000 || ay >= 12000) {
            uint8_t choice;
            if (ax > ay * 2)
                choice = x > 0 ? 3u : 7u;
            else if (ay > ax * 2)
                choice = y > 0 ? 1u : 5u;
            else if (x > 0)
                choice = y > 0 ? 2u : 4u;
            else
                choice = y > 0 ? 8u : 6u;
            output->radial_choice = choice;
            output->actions |= STRONGHOLD_ACTION_RADIAL_CHOICE;
        }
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
