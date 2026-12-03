#ifndef STRONGHOLD_GAMEPAD_STATE_H
#define STRONGHOLD_GAMEPAD_STATE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    STRONGHOLD_PAD_A = 1u << 0,
    STRONGHOLD_PAD_B = 1u << 1,
    STRONGHOLD_PAD_X = 1u << 2,
    STRONGHOLD_PAD_Y = 1u << 3,
    STRONGHOLD_PAD_START = 1u << 4,
    STRONGHOLD_PAD_BACK = 1u << 5,
    STRONGHOLD_PAD_L3 = 1u << 6,
    STRONGHOLD_PAD_R3 = 1u << 7,
    STRONGHOLD_PAD_LB = 1u << 8,
    STRONGHOLD_PAD_RB = 1u << 9,
    STRONGHOLD_PAD_GUIDE = 1u << 10,
    STRONGHOLD_PAD_DPAD_UP = 1u << 11,
    STRONGHOLD_PAD_DPAD_DOWN = 1u << 12,
    STRONGHOLD_PAD_DPAD_LEFT = 1u << 13,
    STRONGHOLD_PAD_DPAD_RIGHT = 1u << 14,
    STRONGHOLD_PAD_LT = 1u << 15,
    STRONGHOLD_PAD_RT = 1u << 16
};

typedef struct {
    int16_t left_x;
    int16_t left_y;
    int16_t right_x;
    int16_t right_y;
    uint16_t buttons;
    uint8_t left_trigger;
    uint8_t right_trigger;
} StrongholdGamepadSample;

typedef struct {
    int32_t cursor_x_fp;
    int32_t cursor_y_fp;
    int32_t camera_x_fp;
    int32_t camera_y_fp;
    uint32_t held;
    uint32_t pressed;
    uint32_t released;
} StrongholdGamepadState;

/* 16.16 fixed-point cursor/camera state; no system pointer or mouse events. */
void stronghold_gamepad_update(
    StrongholdGamepadState *state,
    const StrongholdGamepadSample *sample,
    uint32_t viewport_width,
    uint32_t viewport_height,
    int32_t cursor_speed_fp,
    int32_t camera_speed_fp,
    int32_t camera_max_x_fp,
    int32_t camera_max_y_fp);

#endif
