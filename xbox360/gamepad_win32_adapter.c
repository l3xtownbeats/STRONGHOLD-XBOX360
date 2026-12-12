#include "gamepad_win32_adapter.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

enum {
    VK_CONTROL = 0x11,
    VK_SHIFT = 0x10,
    VK_ESCAPE = 0x1B,
    VK_LEFT = 0x25,
    VK_UP = 0x26,
    VK_RIGHT = 0x27,
    VK_DOWN = 0x28,
    VK_P = 0x50,
    VK_0 = 0x30,
    VK_9 = 0x39,
    MOUSE_LEFT = 1u,
    MOUSE_RIGHT = 2u,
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

void stronghold_gamepad_win32_adapter_init(
    StrongholdGamepadWin32AdapterState *adapter)
{
    if (adapter != NULL)
        memset(adapter, 0, sizeof(*adapter));
}

static bool detect_left_double_click(
    StrongholdGamepadWin32AdapterState *adapter,
    const StrongholdGamepadSample *sample,
    const StrongholdGamepadState *state)
{
    if ((state->pressed & STRONGHOLD_PAD_A) == 0u)
        return false;

    /* Shift-click is selection extension, never a double-click gesture. */
    if (sample->left_trigger >= 30u) {
        adapter->last_left_click_valid = false;
        return false;
    }

    const int32_t x = cursor_pixels(state->cursor_x_fp);
    const int32_t y = cursor_pixels(state->cursor_y_fp);
    const uint64_t elapsed = state->frame_number -
        adapter->last_left_click_frame;
    int64_t dx = (int64_t)x - adapter->last_left_click_x;
    int64_t dy = (int64_t)y - adapter->last_left_click_y;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;

    if (adapter->last_left_click_valid &&
        elapsed <= 30u && dx <= 8 && dy <= 8) {
        adapter->last_left_click_valid = false;
        return true;
    }

    adapter->last_left_click_frame = state->frame_number;
    adapter->last_left_click_x = x;
    adapter->last_left_click_y = y;
    adapter->last_left_click_valid = true;
    return false;
}

static uint8_t group_virtual_key(uint8_t group)
{
    if (group <= 9u)
        return (uint8_t)(VK_0 + group);
    return group == 10u ? (uint8_t)VK_0 : 0u;
}

bool stronghold_gamepad_win32_apply(
    StrongholdGamepadWin32AdapterState *adapter,
    StrongholdWin32HleContext *guest,
    const StrongholdGamepadSample *sample,
    const StrongholdGamepadState *state,
    const StrongholdPadCommandOutput *commands)
{
    if (adapter == NULL || guest == NULL || sample == NULL ||
        state == NULL || commands == NULL)
        return false;

    const uint32_t buttons = sample->buttons;
    const bool dpad_left = (buttons & STRONGHOLD_PAD_DPAD_LEFT) != 0u;
    const bool dpad_up = (buttons & STRONGHOLD_PAD_DPAD_UP) != 0u;
    const bool dpad_right = (buttons & STRONGHOLD_PAD_DPAD_RIGHT) != 0u;
    const bool dpad_down = (buttons & STRONGHOLD_PAD_DPAD_DOWN) != 0u;

    /* A/X remain literal guest mouse buttons. The original Stronghold HD
     * keyboard contract uses Escape for back/cancel and P for pause. */
    set_key(guest, VK_ESCAPE, (buttons & STRONGHOLD_PAD_B) != 0u);
    set_key(guest, VK_P, (buttons & STRONGHOLD_PAD_START) != 0u);
    /* LT + A exactly reproduces Shift + left-click/drag from Stronghold PC:
     * add/remove one unit or append a rectangular selection. */
    set_key(guest, VK_SHIFT,
        sample->left_trigger >= 30u &&
        (buttons & STRONGHOLD_PAD_A) != 0u);

    /* Stronghold HD assigns groups with Ctrl+number and recalls them with
     * the number alone. Emit a one-frame key chord only on a resolved group
     * event; never turn a held D-pad direction into repeated keyboard input. */
    for (uint8_t key = VK_0; key <= VK_9; ++key)
        set_key(guest, key, false);
    const uint32_t group_actions = STRONGHOLD_ACTION_GROUP_SELECT |
        STRONGHOLD_ACTION_GROUP_PREV | STRONGHOLD_ACTION_GROUP_NEXT |
        STRONGHOLD_ACTION_GROUP_ASSIGN;
    const bool group_event = (commands->actions & group_actions) != 0u;
    const uint8_t group_key = group_event
        ? group_virtual_key(commands->selected_group) : 0u;
    const bool group_assign = group_key != 0u &&
        (commands->actions & STRONGHOLD_ACTION_GROUP_ASSIGN) != 0u;
    set_key(guest, VK_CONTROL, group_assign);
    if (group_key != 0u)
        set_key(guest, group_key, true);

    /* Stronghold HD's native map-scroll contract is the four cursor keys.
     * In world/build/squad contexts, feed the processed right-stick direction
     * straight into those guest keys. The left-stick virtual mouse is untouched.
     * Menus keep exclusive D-pad arrow navigation and suppress camera arrows. */
    const bool ui_context =
        commands->context == STRONGHOLD_PAD_CONTEXT_MENU ||
        commands->context == STRONGHOLD_PAD_CONTEXT_PAUSE ||
        commands->context == STRONGHOLD_PAD_CONTEXT_SETTINGS ||
        commands->context == STRONGHOLD_PAD_CONTEXT_MAP;
    const bool pan_left = !ui_context && state->camera_axis_x_q1000 < 0;
    const bool pan_up = !ui_context && state->camera_axis_y_q1000 > 0;
    const bool pan_right = !ui_context && state->camera_axis_x_q1000 > 0;
    const bool pan_down = !ui_context && state->camera_axis_y_q1000 < 0;
    set_key(guest, VK_LEFT, ui_context ? dpad_left : pan_left);
    set_key(guest, VK_UP, ui_context ? dpad_up : pan_up);
    set_key(guest, VK_RIGHT, ui_context ? dpad_right : pan_right);
    set_key(guest, VK_DOWN, ui_context ? dpad_down : pan_down);

    const uint32_t mouse_buttons =
        ((buttons & STRONGHOLD_PAD_A) != 0u ? MOUSE_LEFT : 0u) |
        ((buttons & STRONGHOLD_PAD_X) != 0u ? MOUSE_RIGHT : 0u);
    const int32_t cursor_x = cursor_pixels(state->cursor_x_fp);
    const int32_t cursor_y = cursor_pixels(state->cursor_y_fp);
    const bool left_double_click =
        detect_left_double_click(adapter, sample, state);
    stronghold_user32_hle_set_host_mouse_state_ex(
        guest, cursor_x, cursor_y, mouse_buttons, left_double_click);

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

bool stronghold_gamepad_win32_release(
    StrongholdGamepadWin32AdapterState *adapter,
    StrongholdWin32HleContext *guest)
{
    if (adapter == NULL || guest == NULL)
        return false;
    adapter->last_left_click_valid = false;
    /* release_host_input predates the V8 pause/group keyboard contract.
     * Explicitly neutralise every key added by that mapping as well, so a
     * disconnect/Guide transition cannot leave P, Ctrl or a group number held. */
    set_key(guest, VK_ESCAPE, false);
    set_key(guest, VK_P, false);
    set_key(guest, VK_CONTROL, false);
    set_key(guest, VK_SHIFT, false);
    set_key(guest, VK_LEFT, false);
    set_key(guest, VK_UP, false);
    set_key(guest, VK_RIGHT, false);
    set_key(guest, VK_DOWN, false);
    for (uint8_t key = VK_0; key <= VK_9; ++key)
        set_key(guest, key, false);

    stronghold_user32_hle_release_host_input(guest);
    return true;
}
