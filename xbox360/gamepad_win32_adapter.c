#include "gamepad_win32_adapter.h"

#include <limits.h>
#include <stdint.h>

enum {
    VK_BACK = 0x08,
    VK_TAB = 0x09,
    VK_RETURN = 0x0D,
    VK_ESCAPE = 0x1B,
    VK_SPACE = 0x20,
    VK_LEFT = 0x25,
    VK_UP = 0x26,
    VK_RIGHT = 0x27,
    VK_DOWN = 0x28,
    MOUSE_LEFT = 1u,
    MOUSE_RIGHT = 2u,
    RIGHT_STICK_DEADZONE_RAW = 3932,
    WHEEL_DELTA = 120
};

static void set_key(
    StrongholdWin32HleContext *guest,
    uint8_t key,
    bool down)
{
    stronghold_win32_hle_set_user32_key_state(
        guest, key, down ? (int16_t)0x8000 : 0);
}

static int32_t cursor_pixels(int32_t value_fp)
{
    if (value_fp <= 0)
        return 0;
    return value_fp / 65536;
}

bool stronghold_gamepad_win32_apply(
    StrongholdWin32HleContext *guest,
    const StrongholdGamepadSample *sample,
    const StrongholdGamepadState *state,
    const StrongholdPadCommandOutput *commands)
{
    if (guest == NULL || sample == NULL || state == NULL || commands == NULL)
        return false;

    const uint32_t buttons = sample->buttons;
    const bool dpad_left = (buttons & STRONGHOLD_PAD_DPAD_LEFT) != 0u;
    const bool dpad_up = (buttons & STRONGHOLD_PAD_DPAD_UP) != 0u;
    const bool dpad_right = (buttons & STRONGHOLD_PAD_DPAD_RIGHT) != 0u;
    const bool dpad_down = (buttons & STRONGHOLD_PAD_DPAD_DOWN) != 0u;

    /* Face/system buttons remain conventional PC key events. */
    set_key(guest, VK_ESCAPE,
        (buttons & (STRONGHOLD_PAD_B | STRONGHOLD_PAD_BACK)) != 0u);
    set_key(guest, VK_RETURN, (buttons & STRONGHOLD_PAD_START) != 0u);
    set_key(guest, VK_SPACE, (buttons & STRONGHOLD_PAD_X) != 0u);
    set_key(guest, VK_TAB, (buttons & STRONGHOLD_PAD_Y) != 0u);

    /* D-pad and right stick both provide navigation/camera arrow keys. */
    set_key(guest, VK_LEFT,
        dpad_left || sample->right_x < -RIGHT_STICK_DEADZONE_RAW);
    set_key(guest, VK_UP,
        dpad_up || sample->right_y < -RIGHT_STICK_DEADZONE_RAW);
    set_key(guest, VK_RIGHT,
        dpad_right || sample->right_x > RIGHT_STICK_DEADZONE_RAW);
    set_key(guest, VK_DOWN,
        dpad_down || sample->right_y > RIGHT_STICK_DEADZONE_RAW);

    const uint32_t mouse_buttons =
        ((buttons & STRONGHOLD_PAD_A) != 0u ? MOUSE_LEFT : 0u) |
        (sample->right_trigger >= 30u ? MOUSE_RIGHT : 0u);
    const int32_t cursor_x = cursor_pixels(state->cursor_x_fp);
    const int32_t cursor_y = cursor_pixels(state->cursor_y_fp);
    stronghold_user32_hle_set_host_mouse_state(
        guest, cursor_x, cursor_y, mouse_buttons);

    /* LT tap/hold gestures are already arbitrated by pad_commands.c. Forward
     * those resolved zoom actions as real WM_MOUSEWHEEL deltas. */
    if ((commands->actions & STRONGHOLD_ACTION_ZOOM_CYCLE) != 0u) {
        stronghold_user32_hle_set_host_mouse_wheel(
            guest, cursor_x, cursor_y, WHEEL_DELTA, 0u);
    }
    if ((commands->actions & STRONGHOLD_ACTION_ZOOM_FINE) != 0u) {
        const int32_t scaled =
            ((int32_t)commands->zoom_axis_q1000 * WHEEL_DELTA) / 1000;
        const int32_t bounded = scaled > INT16_MAX ? INT16_MAX :
            (scaled < INT16_MIN ? INT16_MIN : scaled);
        if (bounded != 0) {
            stronghold_user32_hle_set_host_mouse_wheel(
                guest, cursor_x, cursor_y, (int16_t)bounded, 0u);
        }
    }
    return true;
}

bool stronghold_gamepad_win32_release(StrongholdWin32HleContext *guest)
{
    if (guest == NULL)
        return false;
    stronghold_user32_hle_release_host_input(guest);
    return true;
}
