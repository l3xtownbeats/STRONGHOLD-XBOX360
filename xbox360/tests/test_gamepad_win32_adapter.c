#include "gamepad_win32_adapter.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static bool has_message(
    const StrongholdWin32HleContext *guest, uint32_t message_id)
{
    for (uint32_t i = 0u; i < guest->user32_message_count; ++i) {
        const uint32_t index =
            (guest->user32_message_head + i) % STRONGHOLD_WIN32_USER32_MAX_MESSAGES;
        const StrongholdWin32User32Message *const message =
            &guest->user32_messages[index];
        if (message->valid && message->message == message_id)
            return true;
    }
    return false;
}

static bool has_wheel_message(const StrongholdWin32HleContext *guest, int16_t delta)
{
    for (uint32_t i = 0u; i < guest->user32_message_count; ++i) {
        const uint32_t index =
            (guest->user32_message_head + i) % STRONGHOLD_WIN32_USER32_MAX_MESSAGES;
        const StrongholdWin32User32Message *const message =
            &guest->user32_messages[index];
        if (message->valid && message->message == 0x020Au &&
            (int16_t)(message->wparam >> 16) == delta)
            return true;
    }
    return false;
}

static void test_full_xam_sample_maps_to_guest_win32_input(void)
{
    uint8_t arena[0x10000] = {0};
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext guest;
    StrongholdGamepadWin32AdapterState adapter;
    stronghold_gamepad_win32_adapter_init(&adapter);
    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&guest, &memory));
    /* USER32 wheel/mouse messages require a focused guest window. This
     * synthetic focus target isolates adapter routing from window creation. */
    guest.user32_focus_hwnd = UINT32_C(0x70000001);
    guest.user32_active_hwnd = guest.user32_focus_hwnd;

    StrongholdGamepadSample sample = {
        .left_x = 0,
        .left_y = 0,
        .right_x = 12000,
        .right_y = -12000,
        .buttons = STRONGHOLD_PAD_A | STRONGHOLD_PAD_B |
            STRONGHOLD_PAD_X | STRONGHOLD_PAD_Y | STRONGHOLD_PAD_START |
            STRONGHOLD_PAD_BACK | STRONGHOLD_PAD_DPAD_UP |
            STRONGHOLD_PAD_DPAD_DOWN | STRONGHOLD_PAD_DPAD_LEFT,
        .left_trigger = 0u,
        .right_trigger = 255u
    };
    StrongholdGamepadState state = {
        .cursor_x_fp = 321 * 65536,
        .cursor_y_fp = 654 * 65536
    };
    StrongholdPadCommandOutput commands = {
        .actions = STRONGHOLD_ACTION_ZOOM_CYCLE | STRONGHOLD_ACTION_ZOOM_FINE,
        .context = STRONGHOLD_PAD_CONTEXT_MENU,
        .zoom_axis_q1000 = 500
    };

    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));

    const uint8_t mapped_keys[] = {0x1Bu, 0x25u, 0x26u, 0x28u, 0x50u};
    for (size_t i = 0u; i < sizeof(mapped_keys); ++i)
        assert(((uint16_t)guest.user32_key_state[mapped_keys[i]] & 0x8000u) != 0u);

    assert(guest.user32_mouse_buttons == 3u);
    assert(guest.user32_cursor_x == 321);
    assert(guest.user32_cursor_y == 654);
    assert(has_wheel_message(&guest, 180));
}

static void test_right_stick_routes_native_map_pan_without_moving_cursor(void)
{
    uint8_t arena[0x10000] = {0};
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext guest;
    StrongholdGamepadWin32AdapterState adapter;
    stronghold_gamepad_win32_adapter_init(&adapter);
    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&guest, &memory));
    guest.user32_focus_hwnd = UINT32_C(0x70000003);
    guest.user32_active_hwnd = guest.user32_focus_hwnd;

    StrongholdGamepadSample sample = {.right_x = 20000, .right_y = -20000};
    StrongholdGamepadState state = {
        .cursor_x_fp = 100 * 65536, .cursor_y_fp = 120 * 65536
    };
    const int32_t cursor_x = state.cursor_x_fp;
    const int32_t cursor_y = state.cursor_y_fp;
    stronghold_gamepad_update_tuned(
        &state, &sample, 1280u, 720u, 65536, 65536,
        100 * 65536, 100 * 65536, 8u, 12u, false, false, false);
    assert(state.camera_axis_x_q1000 > 0 && state.camera_axis_y_q1000 < 0);

    StrongholdPadCommandOutput commands = {.context = STRONGHOLD_PAD_CONTEXT_IDLE};
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x27u] & 0x8000u) != 0u); /* VK_RIGHT */
    assert(((uint16_t)guest.user32_key_state[0x28u] & 0x8000u) != 0u); /* VK_DOWN */
    assert(((uint16_t)guest.user32_key_state[0x25u] & 0x8000u) == 0u);
    assert(((uint16_t)guest.user32_key_state[0x26u] & 0x8000u) == 0u);
    assert(state.cursor_x_fp == cursor_x && state.cursor_y_fp == cursor_y);

    sample.right_x = -20000;
    sample.right_y = 20000;
    stronghold_gamepad_update_tuned(
        &state, &sample, 1280u, 720u, 65536, 65536,
        100 * 65536, 100 * 65536, 8u, 12u, false, false, false);
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x25u] & 0x8000u) != 0u); /* VK_LEFT */
    assert(((uint16_t)guest.user32_key_state[0x26u] & 0x8000u) != 0u); /* VK_UP */
    assert(((uint16_t)guest.user32_key_state[0x27u] & 0x8000u) == 0u);
    assert(((uint16_t)guest.user32_key_state[0x28u] & 0x8000u) == 0u);

    /* UI context reserves arrows for D-pad navigation; RS does not hijack it. */
    sample.right_x = 20000;
    sample.right_y = 20000;
    sample.buttons = STRONGHOLD_PAD_DPAD_LEFT;
    stronghold_gamepad_update_tuned(
        &state, &sample, 1280u, 720u, 65536, 65536,
        100 * 65536, 100 * 65536, 8u, 12u, false, false, false);
    commands.context = STRONGHOLD_PAD_CONTEXT_MENU;
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x25u] & 0x8000u) != 0u);
    assert(((uint16_t)guest.user32_key_state[0x27u] & 0x8000u) == 0u);
    assert(((uint16_t)guest.user32_key_state[0x26u] & 0x8000u) == 0u);
}
static void test_native_pause_key_and_control_groups(void)
{
    uint8_t arena[0x10000] = {0};
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext guest;
    StrongholdGamepadWin32AdapterState adapter;
    stronghold_gamepad_win32_adapter_init(&adapter);
    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&guest, &memory));
    guest.user32_focus_hwnd = UINT32_C(0x70000004);
    guest.user32_active_hwnd = guest.user32_focus_hwnd;

    StrongholdGamepadSample sample = {
        .buttons = STRONGHOLD_PAD_B | STRONGHOLD_PAD_START
    };
    StrongholdGamepadState state = {
        .cursor_x_fp = 100 * 65536,
        .cursor_y_fp = 120 * 65536
    };
    StrongholdPadCommandOutput commands = {
        .context = STRONGHOLD_PAD_CONTEXT_PAUSE
    };
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x1Bu] & 0x8000u) != 0u);
    assert(((uint16_t)guest.user32_key_state[0x50u] & 0x8000u) != 0u);

    /* Releasing the controls releases both native keys. */
    sample.buttons = 0u;
    commands.actions = 0u;
    commands.context = STRONGHOLD_PAD_CONTEXT_IDLE;
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x1Bu] & 0x8000u) == 0u);
    assert(((uint16_t)guest.user32_key_state[0x50u] & 0x8000u) == 0u);

    /* Recall a saved group with a single native number-key pulse. */
    commands.actions = STRONGHOLD_ACTION_GROUP_SELECT;
    commands.selected_group = 2u;
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x32u] & 0x8000u) != 0u);
    assert(((uint16_t)guest.user32_key_state[0x11u] & 0x8000u) == 0u);

    /* The original PC contract also reserves group zero. */
    commands.actions = 0u;
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    commands.actions = STRONGHOLD_ACTION_GROUP_SELECT;
    commands.selected_group = 0u;
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x30u] & 0x8000u) != 0u);
    assert(((uint16_t)guest.user32_key_state[0x11u] & 0x8000u) == 0u);

    commands.actions = 0u;
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x32u] & 0x8000u) == 0u);

    /* Logical group ten maps to the original PC group-zero hotkey. */
    commands.actions = STRONGHOLD_ACTION_GROUP_SELECT;
    commands.selected_group = 10u;
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x30u] & 0x8000u) != 0u);
    commands.actions = 0u;
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x30u] & 0x8000u) == 0u);

    /* Assign the current selection with the original Ctrl+number chord. */
    commands.actions = STRONGHOLD_ACTION_GROUP_ASSIGN;
    commands.selected_group = 3u;
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x11u] & 0x8000u) != 0u);
    assert(((uint16_t)guest.user32_key_state[0x33u] & 0x8000u) != 0u);

    commands.actions = 0u;
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x11u] & 0x8000u) == 0u);
    assert(((uint16_t)guest.user32_key_state[0x33u] & 0x8000u) == 0u);

    /* LB/RB group cycling is translated into a native group recall as well. */
    commands.actions = STRONGHOLD_ACTION_GROUP_NEXT;
    commands.selected_group = 4u;
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x34u] & 0x8000u) != 0u);
}

static void test_left_trigger_plus_a_is_native_shift_selection(void)
{
    uint8_t arena[0x10000] = {0};
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext guest;
    StrongholdGamepadWin32AdapterState adapter;
    stronghold_gamepad_win32_adapter_init(&adapter);
    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&guest, &memory));
    guest.user32_focus_hwnd = UINT32_C(0x70000005);
    guest.user32_active_hwnd = guest.user32_focus_hwnd;

    const StrongholdGamepadState state = {
        .cursor_x_fp = 100 * 65536,
        .cursor_y_fp = 120 * 65536
    };
    StrongholdGamepadSample sample = {
        .buttons = STRONGHOLD_PAD_A,
        .left_trigger = 255u
    };
    StrongholdPadCommandOutput commands = {0};
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x10u] & 0x8000u) != 0u);
    assert(guest.user32_mouse_buttons == 1u);

    sample.buttons = 0u;
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &sample, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x10u] & 0x8000u) == 0u);
    assert(guest.user32_mouse_buttons == 0u);
}

static void test_disconnect_releases_host_keys_and_mouse_buttons(void)
{
    uint8_t arena[0x10000] = {0};
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext guest;
    StrongholdGamepadWin32AdapterState adapter;
    stronghold_gamepad_win32_adapter_init(&adapter);
    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&guest, &memory));
    guest.user32_focus_hwnd = UINT32_C(0x70000002);
    guest.user32_active_hwnd = guest.user32_focus_hwnd;

    const StrongholdGamepadSample held = {
        .buttons = STRONGHOLD_PAD_A | STRONGHOLD_PAD_B |
            STRONGHOLD_PAD_START | STRONGHOLD_PAD_X | STRONGHOLD_PAD_Y |
            STRONGHOLD_PAD_DPAD_UP,
        .right_trigger = 255u
    };
    const StrongholdGamepadState state = {
        .cursor_x_fp = 80 * 65536,
        .cursor_y_fp = 90 * 65536
    };
    const StrongholdPadCommandOutput commands = {
        .actions = STRONGHOLD_ACTION_GROUP_ASSIGN,
        .selected_group = 2u
    };
    assert(stronghold_gamepad_win32_apply(&adapter, &guest, &held, &state, &commands));
    assert(((uint16_t)guest.user32_key_state[0x11u] & 0x8000u) != 0u);
    assert(((uint16_t)guest.user32_key_state[0x32u] & 0x8000u) != 0u);
    assert(stronghold_gamepad_win32_release(&adapter, &guest));

    const uint8_t mapped_keys[] = {0x1Bu,0x26u,0x50u,0x11u,0x10u,0x32u,0x30u,0x39u};
    for (size_t i = 0u; i < sizeof(mapped_keys); ++i)
        assert(((uint16_t)guest.user32_key_state[mapped_keys[i]] & 0x8000u) == 0u);
    assert(guest.user32_mouse_buttons == 0u);
}

static void test_double_tap_a_becomes_native_win32_double_click(void)
{
    uint8_t arena[0x10000] = {0};
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext guest;
    StrongholdGamepadWin32AdapterState adapter;
    stronghold_gamepad_win32_adapter_init(&adapter);
    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&guest, &memory));
    guest.user32_focus_hwnd = UINT32_C(0x70000006);
    guest.user32_active_hwnd = guest.user32_focus_hwnd;

    StrongholdGamepadSample sample = {.buttons = STRONGHOLD_PAD_A};
    StrongholdGamepadState state = {
        .cursor_x_fp = 240 * 65536,
        .cursor_y_fp = 180 * 65536,
        .pressed = STRONGHOLD_PAD_A,
        .frame_number = 100u
    };
    StrongholdPadCommandOutput commands = {0};
    assert(stronghold_gamepad_win32_apply(
        &adapter, &guest, &sample, &state, &commands));
    assert(has_message(&guest, 0x0201u)); /* WM_LBUTTONDOWN */

    sample.buttons = 0u;
    state.pressed = 0u;
    state.released = STRONGHOLD_PAD_A;
    state.frame_number = 101u;
    assert(stronghold_gamepad_win32_apply(
        &adapter, &guest, &sample, &state, &commands));
    assert(has_message(&guest, 0x0202u)); /* WM_LBUTTONUP */

    sample.buttons = STRONGHOLD_PAD_A;
    state.pressed = STRONGHOLD_PAD_A;
    state.released = 0u;
    state.frame_number = 116u;
    assert(stronghold_gamepad_win32_apply(
        &adapter, &guest, &sample, &state, &commands));
    assert(has_message(&guest, 0x0203u)); /* WM_LBUTTONDBLCLK */
}

static void test_invalid_arguments_fail_closed(void)
{
    StrongholdGamepadSample sample = {0};
    StrongholdGamepadState state = {0};
    StrongholdPadCommandOutput commands = {0};
    StrongholdGamepadWin32AdapterState adapter;
    stronghold_gamepad_win32_adapter_init(&adapter);
    assert(!stronghold_gamepad_win32_apply(&adapter, NULL, &sample, &state, &commands));
    assert(!stronghold_gamepad_win32_apply(NULL, (StrongholdWin32HleContext *)1, &sample, &state, &commands));
    assert(!stronghold_gamepad_win32_release(&adapter, NULL));
}

int main(void)
{
    test_full_xam_sample_maps_to_guest_win32_input();
    test_right_stick_routes_native_map_pan_without_moving_cursor();
    test_native_pause_key_and_control_groups();
    test_left_trigger_plus_a_is_native_shift_selection();
    test_disconnect_releases_host_keys_and_mouse_buttons();
    test_double_tap_a_becomes_native_win32_double_click();
    test_invalid_arguments_fail_closed();
    /* RT is no longer a synthetic right mouse button: X alone owns RMB. */
    {
        uint8_t arena[0x10000] = {0};
        StrongholdGuestMemory memory;
        StrongholdWin32HleContext guest;
        StrongholdGamepadWin32AdapterState adapter;
        stronghold_gamepad_win32_adapter_init(&adapter);
        assert(stronghold_guest_memory_init(
            &memory, arena, 0x00400000u, sizeof(arena)));
        assert(stronghold_win32_hle_context_init(&guest, &memory));
        const StrongholdGamepadSample trigger_only = {.right_trigger = 255u};
        const StrongholdGamepadState state = {
            .cursor_x_fp = 10 * 65536, .cursor_y_fp = 20 * 65536
        };
        const StrongholdPadCommandOutput commands = {0};
        assert(stronghold_gamepad_win32_apply(&adapter, &guest, &trigger_only, &state, &commands));
        assert(guest.user32_mouse_buttons == 0u);
    }
    puts("PASS: XAM mouse parity, native right-stick map pan, D-pad UI navigation and zoom wheel");
    return 0;
}
