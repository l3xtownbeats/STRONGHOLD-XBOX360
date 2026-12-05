#ifndef STRONGHOLD_PAD_COMMANDS_H
#define STRONGHOLD_PAD_COMMANDS_H

#include <stdbool.h>
#include <stdint.h>
#include "gamepad_state.h"

typedef enum {
    STRONGHOLD_BUILD_DEFENCE = 0,
    STRONGHOLD_BUILD_FOOD,
    STRONGHOLD_BUILD_TROOPS,
    STRONGHOLD_BUILD_SUPPORT
} StrongholdBuildCategory;

typedef enum {
    STRONGHOLD_SQUAD_PATROL = 0,
    STRONGHOLD_SQUAD_HOLD,
    STRONGHOLD_SQUAD_ATTACK_CHASE
} StrongholdSquadOrderMode;

enum {
    STRONGHOLD_ACTION_CONFIRM             = 1u << 0,
    STRONGHOLD_ACTION_CANCEL              = 1u << 1,
    STRONGHOLD_ACTION_QUICK_CANCEL        = 1u << 2,
    STRONGHOLD_ACTION_CATEGORY_CHANGED    = 1u << 3,
    STRONGHOLD_ACTION_MODE_CHANGED        = 1u << 4,
    STRONGHOLD_ACTION_AUTO_TEMPLATE       = 1u << 5,
    STRONGHOLD_ACTION_ZOOM_PRESET_CYCLE   = 1u << 6,
    STRONGHOLD_ACTION_ZOOM_FINE           = 1u << 7,
    STRONGHOLD_ACTION_ORDER_MODE_CHANGED  = 1u << 8,
    STRONGHOLD_ACTION_ATTACK_MODE         = 1u << 9,
    STRONGHOLD_ACTION_NEXT_GROUP          = 1u << 10,
    STRONGHOLD_ACTION_PREVIOUS_GROUP      = 1u << 11,
    STRONGHOLD_ACTION_BUILD_ITEM_NEXT     = 1u << 12,
    STRONGHOLD_ACTION_PAUSE_MENU          = 1u << 13,
    STRONGHOLD_ACTION_QUICK_SETTINGS      = 1u << 14,
    STRONGHOLD_ACTION_MENU_NAVIGATE       = 1u << 15,
    STRONGHOLD_ACTION_MENU_BACK           = 1u << 16,
    STRONGHOLD_ACTION_MENU_ROOT           = 1u << 17,
    STRONGHOLD_ACTION_MENU_CONFIRM        = 1u << 18,
    STRONGHOLD_ACTION_MENU_APPLY          = 1u << 19,
    STRONGHOLD_ACTION_MENU_PREVIOUS_PAGE  = 1u << 20,
    STRONGHOLD_ACTION_MENU_NEXT_PAGE      = 1u << 21
};

enum {
    STRONGHOLD_LT_TAP_MAX_FRAMES = 9,
    STRONGHOLD_DOUBLE_B_MAX_FRAMES = 12,
    STRONGHOLD_STICK_ACTIVITY_Q1000 = 80
};

typedef struct {
    StrongholdControlMode mode;
    StrongholdBuildCategory category;
    StrongholdSquadOrderMode order_mode;
    uint64_t last_frame;
    uint64_t lt_down_frame;
    uint64_t last_b_frame;
    bool has_frame;
    bool lt_tracking;
    bool lt_fine_used;
    bool b_tap_pending;
    bool b_tap_eligible;
    uint8_t selected_group; /* 0..3; output is 1..4 */
} StrongholdPadCommands;

typedef struct {
    uint32_t actions;
    StrongholdControlMode mode;
    StrongholdBuildCategory category;
    StrongholdSquadOrderMode order_mode;
    uint8_t squad_slot;
    int8_t menu_x;
    int8_t menu_y;
    int16_t zoom_axis_y;
} StrongholdPadCommandOutput;

void stronghold_pad_commands_init(StrongholdPadCommands *commands);
void stronghold_pad_commands_set_mode(
    StrongholdPadCommands *commands,
    StrongholdControlMode mode);

/*
 * Deterministic fixed-frame router. Call once per simulation frame, using the
 * same frame ID supplied to the gamepad poll. The caller applies output.mode
 * to StrongholdGamepadState before the next input tick.
 */
void stronghold_pad_commands_update(
    StrongholdPadCommands *commands,
    const StrongholdGamepadState *pad,
    uint64_t simulation_frame,
    const StrongholdGamepadSample *sample,
    StrongholdPadCommandOutput *output);

#endif
