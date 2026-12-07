#include "win32_hle.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void put_stack(
    StrongholdGuestMemory *memory,
    uint32_t esp,
    uint32_t return_va,
    const uint32_t *args,
    size_t count)
{
    assert(stronghold_guest_write32(memory, esp, return_va));
    for (size_t i = 0; i < count; ++i)
        assert(stronghold_guest_write32(
            memory, esp + 4u + (uint32_t)i * 4u, args[i]));
}

static void init_cpu(
    StrongholdX86CpuState *cpu,
    StrongholdWin32HleContext *context,
    StrongholdGuestMemory *memory,
    uint32_t esp)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->host_context = context;
    cpu->memory = memory;
    cpu->gpr[STRONGHOLD_X86_ESP] = esp;
}

static void inject_key_on_yield(void *user)
{
    StrongholdWin32HleContext *const context =
        (StrongholdWin32HleContext *)user;
    stronghold_win32_hle_set_yield(context, NULL, NULL);
    stronghold_win32_hle_set_user32_key_state(
        context, 0x42u, (int16_t)0x8000);
}

int main(void)
{
    uint8_t arena[0x10000] = {0};
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdX86CpuState cpu;
    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));

    enum {
        ESP = 0x0040E000u,
        WNDCLASS = 0x00401000u,
        CLASS_NAME = 0x00401200u,
        WINDOW_TITLE = 0x00401300u,
        MSG = 0x00401400u
    };

    assert(stronghold_guest_write_bytes(
        &memory, CLASS_NAME, "StrongholdWnd", 13u));
    assert(stronghold_guest_write_bytes(
        &memory, WINDOW_TITLE, "Stronghold", 10u));

    /* WNDCLASSA: style, wndproc, extras, hInstance, icon, cursor, brush,
       menu name, class name. */
    assert(stronghold_guest_write32(&memory, WNDCLASS + 4u, 0x00405000u));
    assert(stronghold_guest_write32(&memory, WNDCLASS + 36u, CLASS_NAME));

    const uint32_t class_args[] = { WNDCLASS };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409000u, class_args, 1u);
    stronghold_user32_hle_register_class_a(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] != 0u);
    const uint32_t atom = cpu.gpr[STRONGHOLD_X86_EAX];

    const uint32_t create_args[] = {
        0u, CLASS_NAME, WINDOW_TITLE, 0x10000000u, 10u, 20u, 1280u, 720u,
        0u, 0u, 0u, 0u
    };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409004u, create_args, 12u);
    stronghold_user32_hle_create_window_ex_a(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] != 0u);
    const uint32_t hwnd = cpu.gpr[STRONGHOLD_X86_EAX];

    const uint32_t show_args[] = { hwnd, 1u };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409008u, show_args, 2u);
    stronghold_user32_hle_show_window(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);

    /* PostMessageA must enter the bounded guest message queue; PeekMessageA
       removes it and writes the exact MSG fields back to guest memory. */
    const uint32_t post_message_args[] = {
        hwnd, 0x0400u, 0x12345678u, 0xA1B2C3D4u
    };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x0040900Au, post_message_args, 4u);
    stronghold_user32_hle_post_message_a(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);

    const uint32_t peek_args[] = { MSG, hwnd, 0u, 0u, 1u };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x0040900Bu, peek_args, 4u);
    stronghold_user32_hle_peek_message_a(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    uint32_t queued_message = 0u, queued_wparam = 0u, queued_lparam = 0u;
    assert(stronghold_guest_read32(&memory, MSG + 4u, &queued_message));
    assert(stronghold_guest_read32(&memory, MSG + 8u, &queued_wparam));
    assert(stronghold_guest_read32(&memory, MSG + 12u, &queued_lparam));
    assert(queued_message == 0x0400u);
    assert(queued_wparam == 0x12345678u);
    assert(queued_lparam == 0xA1B2C3D4u);

    /* Unknown HWNDs are rejected rather than entering the guest queue. */
    const uint32_t invalid_post_args[] = {
        0xF0F0F0F0u, 0x0401u, 1u, 2u
    };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x0040900Cu, invalid_post_args, 4u);
    stronghold_user32_hle_post_message_a(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);

    const uint32_t focus_args[] = { hwnd };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x0040900Cu, focus_args, 1u);
    stronghold_user32_hle_set_focus(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == hwnd);

    /* The earlier PostMessageA test deliberately leaves the USER32 queue
     * independent of this host-input scenario. Isolate the queue so this
     * section checks only host-generated mouse events, not earlier messages. */
    memset(context.user32_messages, 0, sizeof(context.user32_messages));
    context.user32_message_head = 0u;
    context.user32_message_count = 0u;

    /* Host pointer and A/LB mouse buttons become ordinary Win32 queue events. */
    stronghold_user32_hle_set_host_mouse_state(&context, 100, 200, 1u);
    const uint32_t host_peek[] = { MSG, 0u, 0u, 1u };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x0040900Du, host_peek, 4u);
    stronghold_user32_hle_peek_message_a(&cpu);
    uint32_t host_msg = 0u, host_wparam = 0u, host_lparam = 0u;
    assert(stronghold_guest_read32(&memory, MSG + 4u, &host_msg));
    assert(stronghold_guest_read32(&memory, MSG + 8u, &host_wparam));
    assert(stronghold_guest_read32(&memory, MSG + 12u, &host_lparam));
    assert(host_msg == 0x0200u && host_wparam == 1u);
    assert(host_lparam == ((200u << 16) | 100u));

    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x0040900Eu, host_peek, 4u);
    stronghold_user32_hle_peek_message_a(&cpu);
    assert(stronghold_guest_read32(&memory, MSG + 4u, &host_msg));
    assert(stronghold_guest_read32(&memory, MSG + 12u, &host_lparam));
    assert(host_msg == 0x0201u);
    assert(host_lparam == ((200u << 16) | 100u));

    stronghold_user32_hle_set_host_mouse_state(&context, 100, 200, 0u);
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x0040900Fu, host_peek, 4u);
    stronghold_user32_hle_peek_message_a(&cpu);
    assert(stronghold_guest_read32(&memory, MSG + 4u, &host_msg));
    assert(host_msg == 0x0202u);



    /* LT/RS zoom becomes a real WM_MOUSEWHEEL message in the guest queue.
     * Pending deltas are coalesced and saturate to signed-WORD range. */
    stronghold_user32_hle_set_host_mouse_wheel(
        &context, 100, 200, 120, 0u);
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409012u, host_peek, 4u);
    stronghold_user32_hle_peek_message_a(&cpu);
    uint32_t wheel_msg = 0u, wheel_wparam = 0u, wheel_lparam = 0u;
    assert(stronghold_guest_read32(&memory, MSG + 4u, &wheel_msg));
    assert(stronghold_guest_read32(&memory, MSG + 8u, &wheel_wparam));
    assert(stronghold_guest_read32(&memory, MSG + 12u, &wheel_lparam));
    assert(wheel_msg == 0x020Au);
    assert((int16_t)(wheel_wparam >> 16) == 120);
    assert(wheel_lparam == ((200u << 16) | 100u));

    stronghold_user32_hle_set_host_mouse_wheel(
        &context, 101, 201, 60, 0u);
    stronghold_user32_hle_set_host_mouse_wheel(
        &context, 102, 202, 60, 0u);
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409013u, host_peek, 4u);
    stronghold_user32_hle_peek_message_a(&cpu);
    assert(stronghold_guest_read32(&memory, MSG + 4u, &wheel_msg));
    assert(stronghold_guest_read32(&memory, MSG + 8u, &wheel_wparam));
    assert(stronghold_guest_read32(&memory, MSG + 12u, &wheel_lparam));
    assert(wheel_msg == 0x020Au);
    assert((int16_t)(wheel_wparam >> 16) == 120);
    assert(wheel_lparam == ((202u << 16) | 102u));

    stronghold_user32_hle_set_host_mouse_wheel(
        &context, 103, 203, -240, 0u);
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409014u, host_peek, 4u);
    stronghold_user32_hle_peek_message_a(&cpu);
    assert(stronghold_guest_read32(&memory, MSG + 4u, &wheel_msg));
    assert(stronghold_guest_read32(&memory, MSG + 8u, &wheel_wparam));
    assert(wheel_msg == 0x020Au);
    assert((int16_t)(wheel_wparam >> 16) == -240);

    /* A burst of host pointer samples coalesces to the latest WM_MOUSEMOVE. */
    for (uint32_t i = 0u; i < 160u; ++i)
        stronghold_user32_hle_set_host_mouse_state(
            &context, 200 + (int32_t)i, 300 + (int32_t)i, 0u);
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409011u, host_peek, 4u);
    stronghold_user32_hle_peek_message_a(&cpu);
    assert(stronghold_guest_read32(&memory, MSG + 4u, &host_msg));
    assert(stronghold_guest_read32(&memory, MSG + 12u, &host_lparam));
    assert(host_msg == 0x0200u);
    assert(host_lparam == ((459u << 16) | 359u));

    /* GetMessageA yields while idle; host input can wake it with a new key event. */
    stronghold_win32_hle_set_yield(&context, inject_key_on_yield, &context);
    const uint32_t host_get[] = { MSG, 0u, 0u, 0u };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409010u, host_get, 4u);
    stronghold_user32_hle_get_message_a(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(stronghold_guest_read32(&memory, MSG + 4u, &host_msg));
    assert(stronghold_guest_read32(&memory, MSG + 8u, &host_wparam));
    assert(host_msg == 0x0100u && host_wparam == 0x42u);

    init_cpu(&cpu, &context, &memory, ESP);
    stronghold_user32_hle_get_focus(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == hwnd);

    const uint32_t metric_args[] = { 0u };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409010u, metric_args, 1u);
    stronghold_user32_hle_get_system_metrics(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1280u);

    const uint32_t metric_args_y[] = { 1u };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409014u, metric_args_y, 1u);
    stronghold_user32_hle_get_system_metrics(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 720u);

    /* The display HDC shared by GetDC/BeginPaint has a single truthful
     * Xenos mode contract. Physical refresh rate remains intentionally unknown. */
    const uint32_t get_dc_args[] = { hwnd };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409016u, get_dc_args, 1u);
    stronghold_user32_hle_get_dc(&cpu);
    assert(cpu.exception_code == 0u);
    const uint32_t screen_hdc = cpu.gpr[STRONGHOLD_X86_EAX];
    assert(screen_hdc == UINT32_C(0xE4000001));

    const uint32_t cap_indices[] = { 2u, 8u, 10u, 12u, 14u, 24u, 88u, 90u, 116u };
    const uint32_t cap_values[] = {
        1u, 1280u, 720u, 32u, 1u, UINT32_MAX, 96u, 96u, 0u
    };
    for (size_t i = 0u; i < sizeof(cap_indices) / sizeof(cap_indices[0]); ++i) {
        const uint32_t caps_args[] = { screen_hdc, cap_indices[i] };
        init_cpu(&cpu, &context, &memory, ESP);
        put_stack(&memory, ESP, 0x00409030u + (uint32_t)i * 4u,
                  caps_args, 2u);
        stronghold_gdi32_hle_get_device_caps(&cpu);
        assert(cpu.exception_code == 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == cap_values[i]);
    }

    /* Never report the Xenos display capabilities for an unrelated HDC. */
    const uint32_t invalid_caps_args[] = { 0xDEADBEEFu, 8u };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409058u, invalid_caps_args, 2u);
    stronghold_gdi32_hle_get_device_caps(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);

    const uint32_t release_dc_args[] = { hwnd, screen_hdc };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x0040905Cu, release_dc_args, 2u);
    stronghold_user32_hle_release_dc(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);

    const uint32_t cursor_set[] = { 123u, 234u };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409018u, cursor_set, 2u);
    stronghold_user32_hle_set_cursor_pos(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);

    const uint32_t cursor_out[] = { MSG };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x0040901Cu, cursor_out, 1u);
    stronghold_user32_hle_get_cursor_pos(&cpu);
    uint32_t cursor_x = 0u, cursor_y = 0u;
    assert(stronghold_guest_read32(&memory, MSG, &cursor_x));
    assert(stronghold_guest_read32(&memory, MSG + 4u, &cursor_y));
    assert(cursor_x == 123u && cursor_y == 234u);

    stronghold_win32_hle_set_user32_key_state(
        &context, 0x41u, (int16_t)0x8001);
    /* Consume the synthetic WM_KEYDOWN so the later WM_QUIT assertion
       tests quit ordering rather than an unrelated earlier input event. */
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409022u, host_peek, 4u);
    stronghold_user32_hle_peek_message_a(&cpu);
    assert(stronghold_guest_read32(&memory, MSG + 4u, &host_msg));
    assert(host_msg == 0x0100u);
    const uint32_t key_arg[] = { 0x41u };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409020u, key_arg, 1u);
    stronghold_user32_hle_get_async_key_state(&cpu);
    assert((cpu.gpr[STRONGHOLD_X86_EAX] & 0x8000u) != 0u);

    /* A lost XAM sample or an opened Guide overlay must not leave the guest
     * with held Escape/Enter or mouse buttons. Only host-mapped keys are reset. */
    stronghold_win32_hle_set_user32_key_state(
        &context, 0x1Bu, (int16_t)0x8000);
    stronghold_win32_hle_set_user32_key_state(
        &context, 0x0Du, (int16_t)0x8000);
    stronghold_user32_hle_set_host_mouse_state(&context, 123, 234, 3u);
    stronghold_user32_hle_release_host_input(&context);
    assert(((uint16_t)context.user32_key_state[0x1Bu] & 0x8000u) == 0u);
    assert(((uint16_t)context.user32_key_state[0x0Du] & 0x8000u) == 0u);
    assert(context.user32_mouse_buttons == 0u);
    assert(((uint16_t)context.user32_key_state[0x41u] & 0x8000u) != 0u);

    bool saw_escape_up = false;
    bool saw_enter_up = false;
    bool saw_left_up = false;
    bool saw_right_up = false;
    for (uint32_t attempts = 0u;
         context.user32_message_count != 0u && attempts < 16u;
         ++attempts) {
        init_cpu(&cpu, &context, &memory, ESP);
        put_stack(&memory, ESP, 0x00409023u + attempts * 4u,
                  host_peek, 4u);
        stronghold_user32_hle_peek_message_a(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(stronghold_guest_read32(&memory, MSG + 4u, &host_msg));
        assert(stronghold_guest_read32(&memory, MSG + 8u, &host_wparam));
        if (host_msg == 0x0101u && host_wparam == 0x1Bu)
            saw_escape_up = true;
        if (host_msg == 0x0101u && host_wparam == 0x0Du)
            saw_enter_up = true;
        if (host_msg == 0x0202u)
            saw_left_up = true;
        if (host_msg == 0x0205u)
            saw_right_up = true;
    }
    assert(context.user32_message_count == 0u);
    assert(saw_escape_up && saw_enter_up && saw_left_up && saw_right_up);

    const uint32_t post_quit[] = { 7u };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409024u, post_quit, 1u);
    stronghold_user32_hle_post_quit_message(&cpu);

    const uint32_t get_msg[] = { MSG, 0u, 0u, 0u };
    init_cpu(&cpu, &context, &memory, ESP);
    put_stack(&memory, ESP, 0x00409028u, get_msg, 4u);
    stronghold_user32_hle_get_message_a(&cpu);
    uint32_t msg_code = 0u, msg_wparam = 0u;
    assert(stronghold_guest_read32(&memory, MSG + 4u, &msg_code));
    assert(stronghold_guest_read32(&memory, MSG + 8u, &msg_wparam));
    assert(msg_code == 0x12u && msg_wparam == 7u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);


    /* MessageBoxA strings are Win32 ANSI bytes. CR/LF and CP1251 bytes are
     * valid payload, not access violations; the reader still requires a NUL
     * terminator inside its bounded destination. */
    {
        enum {
            MESSAGE_TEXT = 0x00401500u,
            MESSAGE_CAPTION = 0x00401600u
        };
        static const uint8_t message[] = {
            'R','u','n','t','i','m','e',' ','E','r','r','o','r','!',
            '\r','\n',0xCEu,0xF8u,0xE8u,0xE1u,0xEAu,0xE0u,0u
        };
        static const char caption[] =
            "Microsoft Visual C++ Runtime Library";
        assert(stronghold_guest_write_bytes(
            &memory, MESSAGE_TEXT, message, sizeof(message)));
        assert(stronghold_guest_write_bytes(
            &memory, MESSAGE_CAPTION, caption, sizeof(caption)));
        const uint32_t message_args[] = {
            0u, MESSAGE_TEXT, MESSAGE_CAPTION, 0x12010u
        };
        init_cpu(&cpu, &context, &memory, ESP);
        put_stack(&memory, ESP, 0x00409060u, message_args, 4u);
        stronghold_win32_hle_message_box_a(&cpu);
        assert(cpu.exception_code == 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == ESP + 20u);

        /* Last-error is per guest thread, not the legacy context fallback.
         * Verify the Win32 contract through GetLastError on this same thread. */
        init_cpu(&cpu, &context, &memory, ESP);
        put_stack(&memory, ESP, 0x00409064u, NULL, 0u);
        stronghold_win32_hle_get_last_error(&cpu);
        assert(cpu.exception_code == 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 120u);
    }

    assert(atom != 0u);
    printf("user32_hle: PASS\n");
    return 0;
}
