#ifndef STRONGHOLD_RTS_INPUT_H
#define STRONGHOLD_RTS_INPUT_H

#include <stdbool.h>
#include <stdint.h>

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
} StrongholdRtsCategory;

typedef enum {
    STRONGHOLD_RTS_TEMPLATE_NONE = 0,
    STRONGHOLD_RTS_TEMPLATE_TOWER,
    STRONGHOLD_RTS_TEMPLATE_FARM,
    STRONGHOLD_RTS_TEMPLATE_BARRACKS,
    STRONGHOLD_RTS_TEMPLATE_WORKSHOP
} StrongholdRtsTemplate;

typedef enum {
    STRONGHOLD_RTS_ORDER_MOVE = 0,
    STRONGHOLD_RTS_ORDER_PATROL_HOLD,
    STRONGHOLD_RTS_ORDER_ATTACK_CHASE
} StrongholdRtsOrderMode;

enum {
    STRONGHOLD_RTS_BUTTON_A = 1u << 0,
    STRONGHOLD_RTS_BUTTON_B = 1u << 1,
    STRONGHOLD_RTS_BUTTON_X = 1u << 2,
    STRONGHOLD_RTS_BUTTON_Y = 1u << 3,
    STRONGHOLD_RTS_BUTTON_UP = 1u << 4,
    STRONGHOLD_RTS_BUTTON_DOWN = 1u << 5,
    STRONGHOLD_RTS_BUTTON_LEFT = 1u << 6,
    STRONGHOLD_RTS_BUTTON_RIGHT = 1u << 7,
    STRONGHOLD_RTS_BUTTON_LB = 1u << 8,
    STRONGHOLD_RTS_BUTTON_RB = 1u << 9,
    STRONGHOLD_RTS_BUTTON_BACK = 1u << 10,
    STRONGHOLD_RTS_BUTTON_START = 1u << 11
};

enum {
    STRONGHOLD_RTS_ACT_CONFIRM = 1u << 0,
    STRONGHOLD_RTS_ACT_CANCEL = 1u << 1,
    STRONGHOLD_RTS_ACT_RESET = 1u << 2,
    STRONGHOLD_RTS_ACT_MODE_CHANGED = 1u << 3,
    STRONGHOLD_RTS_ACT_AUTO_TEMPLATE = 1u << 4,
    STRONGHOLD_RTS_ACT_CATEGORY_CHANGED = 1u << 5,
    STRONGHOLD_RTS_ACT_GROUP_CHANGED = 1u << 6,
    STRONGHOLD_RTS_ACT_ORDER_CHANGED = 1u << 7,
    STRONGHOLD_RTS_ACT_PAUSE_MENU = 1u << 8,
    STRONGHOLD_RTS_ACT_QUICK_SETTINGS = 1u << 9
};

typedef struct {
    uint32_t buttons;
    int16_t left_x;
    int16_t left_y;
    int16_t right_x;
    int16_t right_y;
    uint8_t left_trigger;
    uint8_t right_trigger;
} StrongholdRtsPadSample;

typedef struct {
    StrongholdRtsMode mode;
    StrongholdRtsCategory category;
    StrongholdRtsOrderMode order_mode;
    int32_t camera_x_fp;
    int32_t camera_y_fp;
    int32_t focus_x_fp;
    int32_t focus_y_fp;
    uint32_t previous_buttons;
    uint8_t selected_group;
} StrongholdRtsInputState;

typedef struct {
    uint32_t pressed;
    uint32_t actions;
    int32_t camera_dx_fp;
    int32_t camera_dy_fp;
    int32_t focus_dx_fp;
    int32_t focus_dy_fp;
    int32_t focus_grid_x;
    int32_t focus_grid_y;
    bool focus_active;
    StrongholdRtsTemplate auto_template;
    StrongholdRtsOrderMode confirm_order_mode;
} StrongholdRtsInputOutput;

void stronghold_rts_input_init(
    StrongholdRtsInputState *state,
    int32_t camera_x_fp,
    int32_t camera_y_fp,
    int32_t focus_x_fp,
    int32_t focus_y_fp);

void stronghold_rts_input_update(
    StrongholdRtsInputState *state,
    const StrongholdRtsPadSample *sample,
    uint32_t delta_ms,
    int32_t camera_speed,
    int32_t focus_speed,
    StrongholdRtsInputOutput *output);

#endif
