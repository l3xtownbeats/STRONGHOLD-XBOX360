#ifndef STRONGHOLD_GAMEPAD_STATE_H
#define STRONGHOLD_GAMEPAD_STATE_H
#include <stdbool.h>
#include <stdint.h>
enum {
    STRONGHOLD_PAD_A = 1u << 0, STRONGHOLD_PAD_B = 1u << 1,
    STRONGHOLD_PAD_X = 1u << 2, STRONGHOLD_PAD_Y = 1u << 3,
    STRONGHOLD_PAD_START = 1u << 4, STRONGHOLD_PAD_BACK = 1u << 5,
    STRONGHOLD_PAD_L3 = 1u << 6, STRONGHOLD_PAD_R3 = 1u << 7,
    STRONGHOLD_PAD_LB = 1u << 8, STRONGHOLD_PAD_RB = 1u << 9,
    STRONGHOLD_PAD_GUIDE = 1u << 10, STRONGHOLD_PAD_DPAD_UP = 1u << 11,
    STRONGHOLD_PAD_DPAD_DOWN = 1u << 12, STRONGHOLD_PAD_DPAD_LEFT = 1u << 13,
    STRONGHOLD_PAD_DPAD_RIGHT = 1u << 14, STRONGHOLD_PAD_LT = 1u << 15,
    STRONGHOLD_PAD_RT = 1u << 16
};
enum { STRONGHOLD_PAD_BUTTON_COUNT = 17 };
typedef enum {
    /* Existing layout: LS pans camera, RS moves pointer. */
    STRONGHOLD_PAD_LAYOUT_CLASSIC = 0,
    /* Console RTS layout: LS moves pointer, RS pans camera. */
    STRONGHOLD_PAD_LAYOUT_HALO_WARS = 1
} StrongholdPadLayout;
typedef struct {
    int16_t left_x, left_y, right_x, right_y;
    uint16_t buttons;
    uint8_t left_trigger, right_trigger;
} StrongholdGamepadSample;
typedef struct {
    int32_t cursor_x_fp, cursor_y_fp;
    int32_t camera_x_fp, camera_y_fp;
    uint32_t held, pressed, released, buffered_pressed;
    uint8_t buffered_age[STRONGHOLD_PAD_BUTTON_COUNT];
    uint64_t frame_number;
} StrongholdGamepadState;
/* Left stick = camera (12% radial deadzone/cubic response);
 * right stick = focus cursor (8% radial deadzone/linear response).
 * Stick-up decreases screen-space Y. */
void stronghold_gamepad_update(
    StrongholdGamepadState *state, const StrongholdGamepadSample *sample,
    uint32_t viewport_width, uint32_t viewport_height,
    int32_t cursor_speed_fp, int32_t camera_speed_fp,
    int32_t camera_max_x_fp, int32_t camera_max_y_fp);
/* Selectable console layout. In HALO_WARS, LT fine zoom consumes RS-Y
 * (the camera vertical axis), not the pointer's LS-Y. */
void stronghold_gamepad_update_layout(
    StrongholdGamepadState *state, const StrongholdGamepadSample *sample,
    uint32_t viewport_width, uint32_t viewport_height,
    int32_t cursor_speed_fp, int32_t camera_speed_fp,
    int32_t camera_max_x_fp, int32_t camera_max_y_fp,
    StrongholdPadLayout layout, bool consume_camera_y_for_zoom);
/* Same legacy update with LS-Y suppressed when LT fine zoom consumes that axis. */
void stronghold_gamepad_update_masked(
    StrongholdGamepadState *state, const StrongholdGamepadSample *sample,
    uint32_t viewport_width, uint32_t viewport_height,
    int32_t cursor_speed_fp, int32_t camera_speed_fp,
    int32_t camera_max_x_fp, int32_t camera_max_y_fp,
    bool consume_left_y_for_zoom);
/* Button edges remain available for the current and following input frame. */
uint32_t stronghold_gamepad_take_pressed(
    StrongholdGamepadState *state, uint32_t button_mask);
#endif
