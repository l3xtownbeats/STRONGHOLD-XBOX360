#include "gamepad_win32_adapter.h"

#include <limits.h>
#include <stdint.h>

enum {
    VK_ESCAPE = 0x1B,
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

    /* Preserve the PC mouse mental model: A is left click, X is right
     * click (holding X also holds the guest's camera-tool mouse gesture).
     * B cancels/back; Start pauses through the guest's Escape path. */
    set_key(guest, VK_ESCAPE,
        (buttons & (STRONGHOLD_PAD_B | STRONGHOLD_PAD_START)) != 0u);

    /* D-pad remains discrete guest/UI navigation. The right stick pans the
     * camera directly; synthesizing arrow keys would double camera motion. */
    const bool ui_context =
        commands->context == STRONGHOLD_PAD_CONTEXT_MENU ||
        commands->context == STRONGHOLD_PAD_CONTEXT_PAUSE ||
        commands->context == STRONGHOLD_PAD_CONTEXT_SETTINGS ||
        commands->context == STRONGHOLD_PAD_CONTEXT_MAP;
    set_key(guest, VK_LEFT, ui_context && dpad_left);
    set_key(guest, VK_UP, ui_context && dpad_up);
    set_key(guest, VK_RIGHT, ui_context && dpad_right);
    set_key(guest, VK_DOWN, ui_context && dpad_down);

    const uint32_t mouse_buttons =
        ((buttons & STRONGHOLD_PAD_A) != 0u ? MOUSE_LEFT : 0u) |
        ((buttons & STRONGHOLD_PAD_X) != 0u ? MOUSE_RIGHT : 0u);
    const int32_t cursor_x = cursor_pixels(state->cursor_x_fp);
    const int32_t cursor_y = cursor_pixels(state->cursor_y_fp);
    stronghold_user32_hle_set_host_mouse_state(
        guest, cursor_x, cursor_y, mouse_buttons);

    /* LT/RT pressure is rate-limited by pad_commands.c into native wheel notches. */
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
