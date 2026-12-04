#ifndef STRONGHOLD_PAD_COMMANDS_H
#define STRONGHOLD_PAD_COMMANDS_H

#include <stdbool.h>
#include <stdint.h>
#include "gamepad_state.h"

enum {
    STRONGHOLD_ACTION_CONFIRM       = 1u << 0,
    STRONGHOLD_ACTION_SELECT_TYPE  = 1u << 1,
    STRONGHOLD_ACTION_SQUAD_SELECT = 1u << 2,
    STRONGHOLD_ACTION_SQUAD_ASSIGN = 1u << 3,
    STRONGHOLD_ACTION_RADIAL_OPEN  = 1u << 4,
    STRONGHOLD_ACTION_RADIAL_CHOICE = 1u << 5,
    STRONGHOLD_ACTION_RECT_SELECT = 1u << 6,
    STRONGHOLD_ACTION_CYCLE_UNIT = 1u << 7,
    STRONGHOLD_ACTION_ZOOM = 1u << 8
};

typedef struct {
    uint32_t last_a_ms;
    uint32_t y_down_ms;
    uint32_t dpad_down_ms[4];
    uint8_t squad_slot;
    bool a_seen;
    bool y_held;
    bool dpad_held[4];
    bool dpad_assigned[4];
    bool radial_open;
} StrongholdPadCommands;

typedef struct {
    uint32_t actions;
    uint8_t squad_slot;
    uint8_t radial_choice;
    int16_t zoom_axis;
} StrongholdPadCommandOutput;

/* Timestamp arithmetic is wrap-safe; call once per input frame. */
void stronghold_pad_commands_update(
    StrongholdPadCommands *commands,
    const StrongholdGamepadState *pad,
    uint32_t now_ms,
    uint32_t selected_unit_count,
    const StrongholdGamepadSample *sample,
    StrongholdPadCommandOutput *output);

#endif
