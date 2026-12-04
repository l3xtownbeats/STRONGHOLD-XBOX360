#ifndef STRONGHOLD_RTS_INPUT_H
#define STRONGHOLD_RTS_INPUT_H

#include <stdbool.h>
#include <stdint.h>

enum {
    STRONGHOLD_RTS_BUTTON_A = 1u << 0,
    STRONGHOLD_RTS_BUTTON_B = 1u << 1,
    STRONGHOLD_RTS_BUTTON_X = 1u << 2,
    STRONGHOLD_RTS_BUTTON_Y = 1u << 3,
    STRONGHOLD_RTS_BUTTON_START = 1u << 4,
    STRONGHOLD_RTS_BUTTON_BACK = 1u << 5,
    STRONGHOLD_RTS_BUTTON_LB = 1u << 8,
    STRONGHOLD_RTS_BUTTON_RB = 1u << 9,
    STRONGHOLD_RTS_BUTTON_UP = 1u << 11,
    STRONGHOLD_RTS_BUTTON_DOWN = 1u << 12,
    STRONGHOLD_RTS_BUTTON_LEFT = 1u << 13,
    STRONGHOLD_RTS_BUTTON_RIGHT = 1u << 14
};

typedef enum {
    STRONGHOLD_RTS_IDLE = 0,
    STRONGHOLD_RTS_BUILD,
    STRONGHOLD_RTS_COMMAND
} StrongholdRtsMode;

typedef enum {
    STRONGHOLD_RTS_DEFENCE = 0,
    STRONGHOLD_RTS_FOOD,
    STRONGHOLD_RTS_TROOPS,
    STRONGHOLD_RTS_SUPPORT
} StrongholdRtsBuildCategory;

typedef enum {
    STRONGHOLD_RTS_ORDER_NONE = 0,
    STRONGHOLD_RTS_ORDER_MOVE,
    STRONGHOLD_RTS_ORDER_PATROL_HOLD,
    STRONGHOLD_RTS_ORDER_ATTACK_CHASE
} StrongholdRtsOrderMode;

typedef struct {
    int16_t left_x, left_y, right_x, right_y;
    uint32_t buttons;
    uint8_t left_trigger, right_trigger;
} StrongholdRtsPadSample;

typedef struct {
    StrongholdRtsMode mode;
    StrongholdRtsBuildCategory category;
    StrongholdRtsOrderMode order_mode;
    uint8_t selected_group;
    int32_t camera_x_fp, camera_y_fp;
    int32_t focus_x_fp, focus_y_fp;
    uint32_t previous_buttons;
} StrongholdRtsInputState;

enum {
    STRONGHOLD_RTS_ACT_CONFIRM = 1u << 0,
    STRONGHOLD_RTS_ACT_CANCEL = 1u << 1,
    STRONGHOLD_RTS_ACT_AUTO_TEMPLATE = 1u << 2,
    STRONGHOLD_RTS_ACT_MODE_CHANGED = 1u << 3,
    STRONGHOLD_RTS_ACT_GROUP_CHANGED = 1u << 4,
    STRONGHOLD_RTS_ACT_ORDER_CHANGED = 1u << 5,
    STRONGHOLD_RTS_ACT_PAUSE_MENU = 1u << 6,
    STRONGHOLD_RTS_ACT_QUICK_SETTINGS = 1u << 7,
    STRONGHOLD_RTS_ACT_CATEGORY_CHANGED = 1u << 8
};

typedef enum {
    STRONGHOLD_RTS_TEMPLATE_NONE = 0,
    STRONGHOLD_RTS_TEMPLATE_TOWER,
    STRONGHOLD_RTS_TEMPLATE_FARM,
    STRONGHOLD_RTS_TEMPLATE_BARRACKS
} StrongholdRtsAutoTemplate;

typedef struct {
    uint32_t actions;
    uint32_t pressed;
    int32_t camera_dx_fp, camera_dy_fp;
    int32_t focus_dx_fp, focus_dy_fp;
    int32_t focus_grid_x, focus_grid_y;
    bool focus_active;
    StrongholdRtsAutoTemplate auto_template;
    StrongholdRtsOrderMode confirm_order_mode;
} StrongholdRtsInputOutput;

void stronghold_rts_input_init(StrongholdRtsInputState *state,
                               int32_t camera_x_fp, int32_t camera_y_fp,
                               int32_t focus_x_fp, int32_t focus_y_fp);

/*
 * Call once per fixed simulation tick. The context-aware entry point consumes
 * button edges while menus/system UI own the controller, but emits no RTS
 * actions. Updating previous_buttons while inactive prevents a held menu
 * button from becoming a false gameplay press when gameplay resumes.
 */
void stronghold_rts_input_update_context(
    StrongholdRtsInputState *state,
    const StrongholdRtsPadSample *sample,
    uint32_t dt_us,
    int32_t camera_speed_fp_per_second,
    int32_t focus_speed_fp_per_second,
    bool gameplay_context_active,
    StrongholdRtsInputOutput *output);

/* Backwards-compatible gameplay-context wrapper. */
void stronghold_rts_input_update(StrongholdRtsInputState *state,
                                 const StrongholdRtsPadSample *sample,
                                 uint32_t dt_us,
                                 int32_t camera_speed_fp_per_second,
                                 int32_t focus_speed_fp_per_second,
                                 StrongholdRtsInputOutput *output);

#endif
