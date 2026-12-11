#ifndef STRONGHOLD_PAD_COMMANDS_H
#define STRONGHOLD_PAD_COMMANDS_H
#include <stdbool.h>
#include <stdint.h>
#include "gamepad_state.h"
typedef enum {
    STRONGHOLD_PAD_CONTEXT_IDLE = 0, STRONGHOLD_PAD_CONTEXT_BUILD,
    STRONGHOLD_PAD_CONTEXT_SQUAD, STRONGHOLD_PAD_CONTEXT_TEMPLATE,
    STRONGHOLD_PAD_CONTEXT_MENU, STRONGHOLD_PAD_CONTEXT_PAUSE,
    STRONGHOLD_PAD_CONTEXT_SETTINGS, STRONGHOLD_PAD_CONTEXT_MAP
} StrongholdPadContext;
typedef enum {
    STRONGHOLD_BUILD_CATEGORY_NONE = 0, STRONGHOLD_BUILD_CATEGORY_DEFENSE,
    STRONGHOLD_BUILD_CATEGORY_FOOD, STRONGHOLD_BUILD_CATEGORY_MILITARY,
    STRONGHOLD_BUILD_CATEGORY_SUPPORT
} StrongholdBuildCategory;
typedef enum {
    STRONGHOLD_TEMPLATE_NONE = 0, STRONGHOLD_TEMPLATE_TOWER,
    STRONGHOLD_TEMPLATE_FARM, STRONGHOLD_TEMPLATE_BARRACKS,
    STRONGHOLD_TEMPLATE_WORKSHOP
} StrongholdTemplateKind;
enum {
    STRONGHOLD_ACTION_CONFIRM = 1u << 0, STRONGHOLD_ACTION_CANCEL = 1u << 1,
    STRONGHOLD_ACTION_RESET = 1u << 2, STRONGHOLD_ACTION_TOGGLE_MODE = 1u << 3,
    STRONGHOLD_ACTION_TEMPLATE = 1u << 4, STRONGHOLD_ACTION_CATEGORY = 1u << 5,
    STRONGHOLD_ACTION_GROUP_NEXT = 1u << 6, STRONGHOLD_ACTION_GROUP_PREV = 1u << 7,
    STRONGHOLD_ACTION_PATROL_HOLD = 1u << 8, STRONGHOLD_ACTION_ATTACK = 1u << 9,
    STRONGHOLD_ACTION_NEXT_BUILDING = 1u << 10, STRONGHOLD_ACTION_ZOOM_CYCLE = 1u << 11,
    STRONGHOLD_ACTION_ZOOM_FINE = 1u << 12, STRONGHOLD_ACTION_OPEN_PAUSE = 1u << 13,
    STRONGHOLD_ACTION_RESUME = 1u << 14, STRONGHOLD_ACTION_OPEN_SETTINGS = 1u << 15,
    STRONGHOLD_ACTION_APPLY_SETTINGS = 1u << 16, STRONGHOLD_ACTION_MENU_UP = 1u << 17,
    STRONGHOLD_ACTION_MENU_DOWN = 1u << 18, STRONGHOLD_ACTION_MENU_LEFT = 1u << 19,
    STRONGHOLD_ACTION_MENU_RIGHT = 1u << 20, STRONGHOLD_ACTION_MENU_BACK = 1u << 21,
    STRONGHOLD_ACTION_MENU_HOME = 1u << 22, STRONGHOLD_ACTION_SQUAD_TYPE = 1u << 23,
    STRONGHOLD_ACTION_STOP = 1u << 24, STRONGHOLD_ACTION_GROUP_SELECT = 1u << 25,
    STRONGHOLD_ACTION_GROUP_ASSIGN = 1u << 26, STRONGHOLD_ACTION_CENTER_CAMERA = 1u << 27,
    STRONGHOLD_ACTION_OPEN_MAP = 1u << 28
};
typedef struct {
    uint32_t last_b_frame, lt_down_frame, group_press_frame;
    int32_t zoom_accumulator_q1000;
    uint8_t pending_group_direction;
    bool group_hold_fired;
    uint8_t selected_group, zoom_level, squad_type_slot;
    StrongholdPadContext context, return_context;
    StrongholdBuildCategory category;
    StrongholdTemplateKind template_kind;
    bool b_pending, lt_was_down, lt_fine_used, lt_suppressed_until_release, patrol_mode, attack_mode;
} StrongholdPadCommands;
typedef struct {
    uint32_t actions;
    StrongholdPadContext context;
    StrongholdBuildCategory category;
    StrongholdTemplateKind template_kind;
    uint8_t selected_group, zoom_level, squad_type_slot;
    int16_t zoom_axis_q1000;
    bool camera_boost, consume_right_y_for_zoom, patrol_mode, attack_mode;
} StrongholdPadCommandOutput;
void stronghold_pad_commands_init(StrongholdPadCommands *commands, StrongholdPadContext initial_context);
/* Drop incomplete button/trigger gestures after disconnect or XAM system UI; preserve user context. */
void stronghold_pad_commands_neutralize(StrongholdPadCommands *commands);
/* Call once per fixed simulation frame, before gameplay action dispatch. */
void stronghold_pad_commands_update(StrongholdPadCommands *commands,
    StrongholdGamepadState *pad, uint32_t frame_number,
    uint32_t selected_unit_count, const StrongholdGamepadSample *sample,
    StrongholdPadCommandOutput *output);
/* Compatibility query: V8 never consumes RS-Y, so camera pan remains independent. */
bool stronghold_pad_commands_will_consume_right_y(
    const StrongholdPadCommands *commands, uint32_t frame_number,
    const StrongholdGamepadSample *sample);
/* A template leaves TEMPLATE only after the native build transaction commits. */
void stronghold_pad_commands_build_result(StrongholdPadCommands *commands, bool committed);
#endif
