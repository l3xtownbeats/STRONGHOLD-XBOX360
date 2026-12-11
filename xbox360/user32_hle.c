#include "win32_hle.h"

#include "recomp_call.h"
#include "recomp_dispatch.h"

#include <stdio.h>
#include <string.h>

enum {
    USER32_WM_NULL = 0x0000u,
    USER32_WM_QUIT = 0x0012u,
    USER32_GWL_WNDPROC = UINT32_C(0xFFFFFFFC),
    USER32_SM_CXSCREEN = 0u,
    USER32_SM_CYSCREEN = 1u,
    USER32_SM_CXFULLSCREEN = 16u,
    USER32_SM_CYFULLSCREEN = 17u,
    USER32_DISP_CHANGE_SUCCESSFUL = 0u,
    USER32_SCREEN_HDC = UINT32_C(0xE4000001),
    GDI32_TECHNOLOGY = 2u,
    GDI32_HORZRES = 8u,
    GDI32_VERTRES = 10u,
    GDI32_BITSPIXEL = 12u,
    GDI32_PLANES = 14u,
    GDI32_NUMCOLORS = 24u,
    GDI32_LOGPIXELSX = 88u,
    GDI32_LOGPIXELSY = 90u,
    GDI32_VREFRESH = 116u
};

static StrongholdWin32HleContext *user32_context(
    StrongholdX86CpuState *cpu)
{
    return cpu != NULL
        ? (StrongholdWin32HleContext *)cpu->host_context
        : NULL;
}

static bool user32_read_args(
    StrongholdX86CpuState *cpu,
    StrongholdWin32HleContext *context,
    uint32_t count,
    uint32_t *args)
{
    if (cpu == NULL || context == NULL || context->memory == NULL ||
        (count != 0u && args == NULL))
        return false;
    const uint32_t esp = cpu->gpr[STRONGHOLD_X86_ESP];
    for (uint32_t i = 0u; i < count; ++i) {
        if (!stronghold_guest_read32(
                context->memory, esp + 4u + i * 4u, &args[i]))
            return false;
    }
    return true;
}

static bool user32_finish(
    StrongholdX86CpuState *cpu,
    StrongholdWin32HleContext *context,
    uint16_t bytes)
{
    if (cpu == NULL || context == NULL || context->memory == NULL ||
        !stronghold_x86_ret32(cpu, context->memory, bytes)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return false;
    }
    return true;
}

static bool user32_read_ascii(
    const StrongholdWin32HleContext *context,
    uint32_t va,
    char *out,
    size_t capacity)
{
    if (context == NULL || context->memory == NULL ||
        va == 0u || out == NULL || capacity == 0u)
        return false;
    for (size_t i = 0u; i + 1u < capacity; ++i) {
        uint8_t value = 0u;
        if (!stronghold_guest_read8(context->memory, va + (uint32_t)i, &value))
            return false;
        out[i] = (char)value;
        if (value == 0u)
            return true;
    }
    out[capacity - 1u] = '\0';
    return false;
}

static StrongholdWin32User32Class *find_class_by_atom(
    StrongholdWin32HleContext *context, uint32_t atom)
{
    if (context == NULL)
        return NULL;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_USER32_MAX_CLASSES; ++i)
        if (context->user32_classes[i].active &&
            context->user32_classes[i].atom == atom)
            return &context->user32_classes[i];
    return NULL;
}

static StrongholdWin32User32Class *find_class_by_name(
    StrongholdWin32HleContext *context, const char *name)
{
    if (context == NULL || name == NULL)
        return NULL;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_USER32_MAX_CLASSES; ++i)
        if (context->user32_classes[i].active &&
            strncmp(context->user32_classes[i].name, name,
                    STRONGHOLD_WIN32_USER32_MAX_CLASS_NAME) == 0)
            return &context->user32_classes[i];
    return NULL;
}

static StrongholdWin32User32Window *find_window(
    StrongholdWin32HleContext *context, uint32_t hwnd)
{
    if (context == NULL || hwnd == 0u)
        return NULL;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_USER32_MAX_WINDOWS; ++i)
        if (context->user32_windows[i].active &&
            context->user32_windows[i].hwnd == hwnd)
            return &context->user32_windows[i];
    return NULL;
}

static bool write_msg(
    StrongholdWin32HleContext *context,
    uint32_t va,
    const StrongholdWin32User32Message *msg)
{
    return context != NULL && context->memory != NULL &&
           stronghold_guest_write32(context->memory, va + 0u, msg->hwnd) &&
           stronghold_guest_write32(context->memory, va + 4u, msg->message) &&
           stronghold_guest_write32(context->memory, va + 8u, msg->wparam) &&
           stronghold_guest_write32(context->memory, va + 12u, msg->lparam) &&
           stronghold_guest_write32(context->memory, va + 16u, msg->time) &&
           stronghold_guest_write32(context->memory, va + 20u,
                                    (uint32_t)msg->x) &&
           stronghold_guest_write32(context->memory, va + 24u,
                                    (uint32_t)msg->y);
}

static void lock_user32_messages(StrongholdWin32HleContext *context)
{
    while (__sync_lock_test_and_set(&context->user32_message_lock, 1u) != 0u) {
        if (context->yield != NULL)
            context->yield(context->yield_user);
        else
            __sync_synchronize();
    }
}

static void unlock_user32_messages(StrongholdWin32HleContext *context)
{
    __sync_lock_release(&context->user32_message_lock);
}

static bool queue_message(
    StrongholdWin32HleContext *context,
    uint32_t hwnd, uint32_t message,
    uint32_t wparam, uint32_t lparam)
{
    if (context == NULL)
        return false;
    lock_user32_messages(context);
    /* Windows coalesces queued WM_MOUSEMOVE messages. Keep only the newest
     * pointer position so a host cursor sampled at 60 Hz cannot fill the
     * bounded guest queue while the PE thread is busy rendering a frame. */
    if (message == UINT32_C(0x020A)) {
        for (uint32_t i = 0u; i < context->user32_message_count; ++i) {
            const uint32_t pending_index =
                (context->user32_message_head + i) %
                STRONGHOLD_WIN32_USER32_MAX_MESSAGES;
            StrongholdWin32User32Message *const pending =
                &context->user32_messages[pending_index];
            if (pending->valid && pending->hwnd == hwnd &&
                pending->message == message) {
                const int32_t old_delta = (int16_t)(pending->wparam >> 16);
                const int32_t add_delta = (int16_t)(wparam >> 16);
                int32_t combined = old_delta + add_delta;
                if (combined > INT16_MAX)
                    combined = INT16_MAX;
                if (combined < INT16_MIN)
                    combined = INT16_MIN;
                pending->wparam =
                    (pending->wparam & UINT32_C(0x0000FFFF)) |
                    ((uint32_t)(uint16_t)combined << 16);
                pending->lparam = lparam;
                pending->time = 0u;
                pending->x = __atomic_load_n(
                    &context->user32_cursor_x, __ATOMIC_RELAXED);
                pending->y = __atomic_load_n(
                    &context->user32_cursor_y, __ATOMIC_RELAXED);
                unlock_user32_messages(context);
                return true;
            }
        }
    }

    if (message == UINT32_C(0x0200)) {
        for (uint32_t i = 0u; i < context->user32_message_count; ++i) {
            const uint32_t pending_index =
                (context->user32_message_head + i) %
                STRONGHOLD_WIN32_USER32_MAX_MESSAGES;
            StrongholdWin32User32Message *const pending =
                &context->user32_messages[pending_index];
            if (pending->valid && pending->hwnd == hwnd &&
                pending->message == message) {
                pending->wparam = wparam;
                pending->lparam = lparam;
                pending->time = 0u;
                pending->x = __atomic_load_n(
                    &context->user32_cursor_x, __ATOMIC_RELAXED);
                pending->y = __atomic_load_n(
                    &context->user32_cursor_y, __ATOMIC_RELAXED);
                unlock_user32_messages(context);
                return true;
            }
        }
    }
    if (context->user32_message_count >= STRONGHOLD_WIN32_USER32_MAX_MESSAGES) {
        unlock_user32_messages(context);
        return false;
    }
    const uint32_t index =
        (context->user32_message_head + context->user32_message_count) %
        STRONGHOLD_WIN32_USER32_MAX_MESSAGES;
    StrongholdWin32User32Message *const slot =
        &context->user32_messages[index];
    *slot = (StrongholdWin32User32Message){
        .hwnd = hwnd,
        .message = message,
        .wparam = wparam,
        .lparam = lparam,
        .time = 0u,
        .x = __atomic_load_n(&context->user32_cursor_x, __ATOMIC_RELAXED),
        .y = __atomic_load_n(&context->user32_cursor_y, __ATOMIC_RELAXED),
        .valid = true
    };
    ++context->user32_message_count;
    unlock_user32_messages(context);
    return true;
}

static bool pop_message(
    StrongholdWin32HleContext *context,
    StrongholdWin32User32Message *out)
{
    if (context == NULL || out == NULL ||
        context->user32_message_count == 0u)
        return false;
    const uint32_t index = context->user32_message_head;
    *out = context->user32_messages[index];
    context->user32_messages[index].valid = false;
    context->user32_message_head =
        (context->user32_message_head + 1u) %
        STRONGHOLD_WIN32_USER32_MAX_MESSAGES;
    --context->user32_message_count;
    return true;
}

static StrongholdWin32User32Message *peek_message(
    StrongholdWin32HleContext *context)
{
    if (context == NULL || context->user32_message_count == 0u)
        return NULL;
    return &context->user32_messages[context->user32_message_head];
}

void stronghold_user32_hle_register_class_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    char class_name[STRONGHOLD_WIN32_USER32_MAX_CLASS_NAME];
    if (cpu == NULL)
        return;
    if (!user32_read_args(cpu, context, 1u, args) ||
        args[0] == 0u ||
        !user32_read_ascii(context, args[0] + 36u, class_name, sizeof(class_name))) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;

    uint32_t wndproc = 0u;
    if (!stronghold_guest_read32(context->memory, args[0] + 4u, &wndproc))
        return;
    StrongholdWin32User32Class *slot = NULL;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_USER32_MAX_CLASSES; ++i) {
        if (!context->user32_classes[i].active) {
            slot = &context->user32_classes[i];
            break;
        }
    }
    if (slot == NULL) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    if (context->user32_next_atom < 1u)
        context->user32_next_atom = 1u;
    *slot = (StrongholdWin32User32Class){0};
    slot->atom = context->user32_next_atom++;
    slot->wndproc = wndproc;
    slot->active = true;
    (void)snprintf(slot->name, sizeof(slot->name), "%s", class_name);
    cpu->gpr[STRONGHOLD_X86_EAX] = slot->atom;
}

void stronghold_user32_hle_create_window_ex_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[12];
    char class_name[STRONGHOLD_WIN32_USER32_MAX_CLASS_NAME] = {0};
    char title[STRONGHOLD_WIN32_USER32_MAX_WINDOW_TEXT] = {0};
    if (cpu == NULL)
        return;
    if (!user32_read_args(cpu, context, 12u, args)) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    /* MAKEINTATOM values are valid class identifiers as well as strings. */
    const bool class_is_atom =
        (args[1] & UINT32_C(0xFFFF0000)) == 0u;
    if ((class_is_atom && args[1] == 0u) ||
        (!class_is_atom &&
         !user32_read_ascii(context, args[1], class_name, sizeof(class_name))) ||
        (args[2] != 0u &&
         !user32_read_ascii(context, args[2], title, sizeof(title)))) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 48u))
        return;

    StrongholdWin32User32Class *const cls = class_is_atom
        ? find_class_by_atom(context, args[1] & UINT32_C(0xFFFF))
        : find_class_by_name(context, class_name);
    StrongholdWin32User32Window *slot = NULL;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_USER32_MAX_WINDOWS; ++i)
        if (!context->user32_windows[i].active) {
            slot = &context->user32_windows[i];
            break;
        }
    if (slot == NULL) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    if (context->user32_next_hwnd < UINT32_C(0xF1000001))
        context->user32_next_hwnd = UINT32_C(0xF1000001);
    *slot = (StrongholdWin32User32Window){0};
    slot->hwnd = context->user32_next_hwnd++;
    slot->wndproc = cls != NULL ? cls->wndproc : 0u;
    slot->class_atom = cls != NULL ? cls->atom : 0u;
    slot->x = (int32_t)args[4];
    slot->y = (int32_t)args[5];
    slot->width = (int32_t)args[6];
    slot->height = (int32_t)args[7];
    if (slot->width <= 0) slot->width = 1280;
    if (slot->height <= 0) slot->height = 720;
    slot->visible = false;
    slot->active = true;
    (void)snprintf(slot->title, sizeof(slot->title), "%s", title);
    __atomic_store_n(&context->user32_active_hwnd, slot->hwnd, __ATOMIC_RELEASE);
    __atomic_store_n(&context->user32_focus_hwnd, slot->hwnd, __ATOMIC_RELEASE);
    cpu->gpr[STRONGHOLD_X86_EAX] = slot->hwnd;
}

void stronghold_user32_hle_destroy_window(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;
    StrongholdWin32User32Window *const w = find_window(context, args[0]);
    if (w == NULL) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    w->active = false;
    w->visible = false;
    if (__atomic_load_n(&context->user32_focus_hwnd, __ATOMIC_ACQUIRE) == args[0])
        __atomic_store_n(&context->user32_focus_hwnd, 0u, __ATOMIC_RELEASE);
    if (__atomic_load_n(&context->user32_active_hwnd, __ATOMIC_ACQUIRE) == args[0])
        __atomic_store_n(&context->user32_active_hwnd, 0u, __ATOMIC_RELEASE);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_show_window(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u))
        return;
    StrongholdWin32User32Window *const w = find_window(context, args[0]);
    const bool was_visible = w != NULL && w->visible;
    if (w != NULL) w->visible = args[1] != 0u;
    cpu->gpr[STRONGHOLD_X86_EAX] = was_visible ? 1u : 0u;
}

void stronghold_user32_hle_update_window(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = find_window(context, args[0]) != NULL;
}

static bool fetch_next_message(
    StrongholdWin32HleContext *context,
    uint32_t guest_msg_va,
    bool remove)
{
    if (context == NULL)
        return false;
    lock_user32_messages(context);
    StrongholdWin32User32Message *const msg = peek_message(context);
    if (msg == NULL) {
        unlock_user32_messages(context);
        return false;
    }
    const StrongholdWin32User32Message snapshot = *msg;
    if (!write_msg(context, guest_msg_va, &snapshot)) {
        unlock_user32_messages(context);
        return false;
    }
    if (remove) {
        StrongholdWin32User32Message ignored;
        (void)pop_message(context, &ignored);
    }
    unlock_user32_messages(context);
    return true;
}

static bool user32_message_pending(StrongholdWin32HleContext *context)
{
    if (context == NULL)
        return false;
    lock_user32_messages(context);
    const bool pending = context->user32_message_count != 0u;
    unlock_user32_messages(context);
    return pending;
}

void stronghold_user32_hle_peek_message_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[4];
    if (cpu == NULL || !user32_read_args(cpu, context, 4u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 16u))
        return;
    if (args[0] == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    if (fetch_next_message(context, args[0], args[3] != 0u))
        cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
    else
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_user32_hle_wait_message(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    if (cpu == NULL)
        return;
    if (!user32_finish(cpu, context, 0u))
        return;
    while (!user32_message_pending(context) &&
           !__atomic_load_n(&context->user32_quit_posted, __ATOMIC_ACQUIRE)) {
        if (context->yield == NULL)
            break;
        context->yield(context->yield_user);
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_get_message_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[4];
    if (cpu == NULL || !user32_read_args(cpu, context, 4u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 16u))
        return;
    if (args[0] == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    for (;;) {
        if (__atomic_exchange_n(
                &context->user32_quit_posted, false, __ATOMIC_ACQ_REL)) {
            StrongholdWin32User32Message quit = {
                .hwnd = 0u, .message = USER32_WM_QUIT,
                .wparam = __atomic_load_n(
                    &context->user32_quit_code, __ATOMIC_RELAXED),
                .lparam = 0u,
                .time = 0u,
                .x = __atomic_load_n(&context->user32_cursor_x, __ATOMIC_RELAXED),
                .y = __atomic_load_n(&context->user32_cursor_y, __ATOMIC_RELAXED),
                .valid = true
            };
            if (!write_msg(context, args[0], &quit)) {
                cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
                return;
            }
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
            return;
        }
        if (fetch_next_message(context, args[0], true)) {
            cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
            return;
        }
        if (context->yield == NULL) {
            StrongholdWin32User32Message null_message = {
                .hwnd = 0u, .message = USER32_WM_NULL,
                .wparam = 0u, .lparam = 0u, .time = 0u,
                .x = __atomic_load_n(&context->user32_cursor_x, __ATOMIC_RELAXED),
                .y = __atomic_load_n(&context->user32_cursor_y, __ATOMIC_RELAXED),
                .valid = true
            };
            if (!write_msg(context, args[0], &null_message)) {
                cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
                return;
            }
            cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
            return;
        }
        context->yield(context->yield_user);
    }
}

void stronghold_user32_hle_dispatch_message_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;

    uint32_t hwnd=0u,msg=0u,wparam=0u,lparam=0u;
    if (!stronghold_guest_read32(context->memory, args[0]+0u, &hwnd) ||
        !stronghold_guest_read32(context->memory, args[0]+4u, &msg) ||
        !stronghold_guest_read32(context->memory, args[0]+8u, &wparam) ||
        !stronghold_guest_read32(context->memory, args[0]+12u, &lparam)) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    StrongholdWin32User32Window *const w = find_window(context, hwnd);
    if (msg == USER32_WM_NULL || w == NULL || w->wndproc == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    const uint32_t original_esp = cpu->gpr[STRONGHOLD_X86_ESP];
    const uint32_t return_eip = cpu->eip;
    const uint32_t nested_esp = original_esp - 20u;
    if (!stronghold_guest_write32(context->memory, nested_esp + 0u, return_eip) ||
        !stronghold_guest_write32(context->memory, nested_esp + 4u, hwnd) ||
        !stronghold_guest_write32(context->memory, nested_esp + 8u, msg) ||
        !stronghold_guest_write32(context->memory, nested_esp + 12u, wparam) ||
        !stronghold_guest_write32(context->memory, nested_esp + 16u, lparam)) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_ESP] = nested_esp;
    if (!stronghold_recomp_dispatch_call(cpu, w->wndproc)) {
        cpu->gpr[STRONGHOLD_X86_ESP] = original_esp;
        cpu->eip = return_eip;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_ESP] = original_esp;
}

void stronghold_user32_hle_translate_message(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_def_window_proc_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[4];
    if (cpu == NULL || !user32_read_args(cpu, context, 4u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 16u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_user32_hle_set_focus(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;
    const uint32_t old = __atomic_exchange_n(
        &context->user32_focus_hwnd, args[0], __ATOMIC_ACQ_REL);
    cpu->gpr[STRONGHOLD_X86_EAX] = old;
}

void stronghold_user32_hle_get_focus(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    if (cpu == NULL)
        return;
    if (!user32_finish(cpu, context, 0u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = __atomic_load_n(
        &context->user32_focus_hwnd, __ATOMIC_ACQUIRE);
}

void stronghold_user32_hle_get_foreground_window(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    if (cpu == NULL)
        return;
    if (!user32_finish(cpu, context, 0u))
        return;
    const uint32_t focus = __atomic_load_n(
        &context->user32_focus_hwnd, __ATOMIC_ACQUIRE);
    cpu->gpr[STRONGHOLD_X86_EAX] = focus != 0u
        ? focus : __atomic_load_n(&context->user32_active_hwnd, __ATOMIC_ACQUIRE);
}

void stronghold_user32_hle_get_active_window(StrongholdX86CpuState *cpu)
{
    stronghold_user32_hle_get_foreground_window(cpu);
}

void stronghold_user32_hle_get_system_metrics(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;
    switch (args[0]) {
        case USER32_SM_CXSCREEN:
        case USER32_SM_CXFULLSCREEN:
            cpu->gpr[STRONGHOLD_X86_EAX] = 1280u;
            break;
        case USER32_SM_CYSCREEN:
        case USER32_SM_CYFULLSCREEN:
            cpu->gpr[STRONGHOLD_X86_EAX] = 720u;
            break;
        default:
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
            break;
    }
}

void stronghold_user32_hle_get_cursor_pos(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;
    if (args[0] == 0u ||
        !stronghold_guest_write32(context->memory, args[0],
            (uint32_t)__atomic_load_n(&context->user32_cursor_x, __ATOMIC_RELAXED)) ||
        !stronghold_guest_write32(context->memory, args[0]+4u,
            (uint32_t)__atomic_load_n(&context->user32_cursor_y, __ATOMIC_RELAXED))) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_set_cursor(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;
    const int16_t previous = __atomic_exchange_n(
        &context->user32_key_state[0xFFu],
        (int16_t)(args[0] != 0u ? 1 : 0), __ATOMIC_ACQ_REL);
    const uint32_t old = previous < 0 ? 1u : 0u;
    cpu->gpr[STRONGHOLD_X86_EAX] = old;
}

void stronghold_user32_hle_load_cursor_from_file_a(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] =
        UINT32_C(0x00040001);
}

void stronghold_user32_hle_set_window_pos(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[7];
    if (cpu == NULL || !user32_read_args(cpu, context, 7u, args)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 28u))
        return;
    StrongholdWin32User32Window *const w = find_window(context, args[0]);
    if (w == NULL) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    w->x = (int32_t)args[2];
    w->y = (int32_t)args[3];
    w->width = (int32_t)args[4];
    w->height = (int32_t)args[5];
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_set_rect(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[5];
    if (cpu == NULL || !user32_read_args(cpu, context, 5u, args)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 20u))
        return;
    if (args[0] == 0u ||
        !stronghold_guest_write32(context->memory, args[0] + 0u, args[1]) ||
        !stronghold_guest_write32(context->memory, args[0] + 4u, args[2]) ||
        !stronghold_guest_write32(context->memory, args[0] + 8u, args[3]) ||
        !stronghold_guest_write32(context->memory, args[0] + 12u, args[4])) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_client_to_screen(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u))
        return;
    StrongholdWin32User32Window *const w = find_window(context, args[0]);
    if (args[1] == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    uint32_t px = 0u, py = 0u;
    if (!stronghold_guest_read32(context->memory, args[1], &px) ||
        !stronghold_guest_read32(context->memory, args[1] + 4u, &py) ||
        !stronghold_guest_write32(
            context->memory, args[1], px + (uint32_t)(w != NULL ? w->x : 0)) ||
        !stronghold_guest_write32(
            context->memory, args[1] + 4u,
            py + (uint32_t)(w != NULL ? w->y : 0))) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_set_cursor_pos(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u))
        return;
    __atomic_store_n(&context->user32_cursor_x, (int32_t)args[0], __ATOMIC_RELAXED);
    __atomic_store_n(&context->user32_cursor_y, (int32_t)args[1], __ATOMIC_RELAXED);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_get_async_key_state(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;
    const uint8_t vk = (uint8_t)(args[0] & 0xFFu);
    cpu->gpr[STRONGHOLD_X86_EAX] =
        (uint32_t)(uint16_t)__atomic_load_n(
            &context->user32_key_state[vk], __ATOMIC_RELAXED);
}

void stronghold_user32_hle_get_dc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;
    (void)args;
    cpu->gpr[STRONGHOLD_X86_EAX] = USER32_SCREEN_HDC;
}

void stronghold_gdi32_hle_get_device_caps(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u))
        return;

    /* Only the modeled Xenos display HDC is accepted. Do not claim physical
     * refresh or DPI data that has not been queried from the console. */
    if (args[0] != USER32_SCREEN_HDC) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    switch (args[1]) {
        case GDI32_TECHNOLOGY:
            cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
            break;
        case GDI32_HORZRES:
            cpu->gpr[STRONGHOLD_X86_EAX] = 1280u;
            break;
        case GDI32_VERTRES:
            cpu->gpr[STRONGHOLD_X86_EAX] = 720u;
            break;
        case GDI32_BITSPIXEL:
            cpu->gpr[STRONGHOLD_X86_EAX] = 32u;
            break;
        case GDI32_PLANES:
            cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
            break;
        case GDI32_NUMCOLORS:
            cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_MAX;
            break;
        case GDI32_LOGPIXELSX:
        case GDI32_LOGPIXELSY:
            cpu->gpr[STRONGHOLD_X86_EAX] = 96u;
            break;
        case GDI32_VREFRESH:
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u; /* not measured on hardware */
            break;
        default:
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
            break;
    }
}

void stronghold_user32_hle_begin_paint(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u))
        return;
    StrongholdWin32User32Window *const w = find_window(context, args[0]);
    if (args[1] == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    uint8_t zero[64] = {0};
    if (!stronghold_guest_write_bytes(context->memory, args[1], zero, sizeof(zero)) ||
        !stronghold_guest_write32(context->memory, args[1] + 0u, USER32_SCREEN_HDC) ||
        !stronghold_guest_write32(context->memory, args[1] + 4u, 1u) ||
        !stronghold_guest_write32(context->memory, args[1] + 8u, 0u) ||
        !stronghold_guest_write32(context->memory, args[1] + 12u, 0u) ||
        !stronghold_guest_write32(
            context->memory, args[1] + 16u,
            (w != NULL ? (uint32_t)w->width : UINT32_C(1280))) ||
        !stronghold_guest_write32(
            context->memory, args[1] + 20u,
            (w != NULL ? (uint32_t)w->height : UINT32_C(720)))) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = USER32_SCREEN_HDC;
}

void stronghold_user32_hle_end_paint(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_release_dc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_get_client_rect(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u))
        return;
    StrongholdWin32User32Window *const w = find_window(context, args[0]);
    const uint32_t width = w != NULL ? (uint32_t)w->width : 1280u;
    const uint32_t height = w != NULL ? (uint32_t)w->height : 720u;
    if (args[1] == 0u ||
        !stronghold_guest_write32(context->memory, args[1]+0u, 0u) ||
        !stronghold_guest_write32(context->memory, args[1]+4u, 0u) ||
        !stronghold_guest_write32(context->memory, args[1]+8u, width) ||
        !stronghold_guest_write32(context->memory, args[1]+12u, height)) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = w != NULL;
}

void stronghold_user32_hle_get_window_rect(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u))
        return;
    StrongholdWin32User32Window *const w = find_window(context, args[0]);
    const int32_t x = w != NULL ? w->x : 0;
    const int32_t y = w != NULL ? w->y : 0;
    const int32_t width = w != NULL ? w->width : 1280;
    const int32_t height = w != NULL ? w->height : 720;
    if (args[1] == 0u ||
        !stronghold_guest_write32(context->memory, args[1]+0u, (uint32_t)x) ||
        !stronghold_guest_write32(context->memory, args[1]+4u, (uint32_t)y) ||
        !stronghold_guest_write32(context->memory, args[1]+8u, (uint32_t)(x+width)) ||
        !stronghold_guest_write32(context->memory, args[1]+12u, (uint32_t)(y+height))) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = w != NULL;
}

void stronghold_user32_hle_adjust_window_rect(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[4];
    if (cpu == NULL || !user32_read_args(cpu, context, 4u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 16u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_set_window_long_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[3];
    if (cpu == NULL || !user32_read_args(cpu, context, 3u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 12u))
        return;
    StrongholdWin32User32Window *const w = find_window(context, args[0]);
    if (w == NULL) { cpu->gpr[STRONGHOLD_X86_EAX] = 0u; return; }
    uint32_t previous = 0u;
    if (args[1] == USER32_GWL_WNDPROC) {
        previous = w->wndproc;
        w->wndproc = args[2];
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = previous;
}

void stronghold_user32_hle_get_window_long_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u))
        return;
    StrongholdWin32User32Window *const w = find_window(context, args[0]);
    if (w == NULL) { cpu->gpr[STRONGHOLD_X86_EAX] = 0u; return; }
    cpu->gpr[STRONGHOLD_X86_EAX] =
        args[1] == USER32_GWL_WNDPROC ? w->wndproc : 0u;
}

void stronghold_user32_hle_set_window_text_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    char text[STRONGHOLD_WIN32_USER32_MAX_WINDOW_TEXT];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args) ||
        !user32_read_ascii(context, args[1], text, sizeof(text))) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u))
        return;
    StrongholdWin32User32Window *const w = find_window(context, args[0]);
    if (w != NULL) (void)snprintf(w->title, sizeof(w->title), "%s", text);
    cpu->gpr[STRONGHOLD_X86_EAX] = w != NULL;
}

void stronghold_user32_hle_is_window(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = find_window(context, args[0]) != NULL;
}

void stronghold_user32_hle_is_window_visible(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u))
        return;
    StrongholdWin32User32Window *const w = find_window(context, args[0]);
    cpu->gpr[STRONGHOLD_X86_EAX] = w != NULL && w->visible;
}

void stronghold_user32_hle_is_iconic(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    if (cpu == NULL)
        return;
    if (!user32_finish(cpu, context, 4u)) return;
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_user32_hle_get_desktop_window(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    if (cpu == NULL) return;
    if (!user32_finish(cpu, context, 0u)) return;
    cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_C(0x00010000);
}

void stronghold_user32_hle_set_foreground_window(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u)) return;
    __atomic_store_n(&context->user32_active_hwnd, args[0], __ATOMIC_RELEASE);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_get_menu(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    if (cpu == NULL) return;
    if (!user32_finish(cpu, context, 4u)) return;
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_user32_hle_change_display_settings_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u)) return;
    cpu->gpr[STRONGHOLD_X86_EAX] = USER32_DISP_CHANGE_SUCCESSFUL;
}

void stronghold_user32_hle_invalidate_rect(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[3];
    if (cpu == NULL || !user32_read_args(cpu, context, 3u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 12u)) return;
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_validate_rect(StrongholdX86CpuState *cpu)
{
    stronghold_user32_hle_invalidate_rect(cpu);
}

void stronghold_user32_hle_register_window_message_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    char text[128];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args) ||
        !user32_read_ascii(context, args[0], text, sizeof(text))) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u)) return;
    uint32_t hash = 5381u;
    for (size_t i=0u;text[i]!='\0';++i) hash=((hash<<5)+hash)^(uint8_t)text[i];
    cpu->gpr[STRONGHOLD_X86_EAX] = 0xC000u | (hash & 0x3FFFu);
}

void stronghold_user32_hle_load_cursor_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[2];
    if (cpu == NULL || !user32_read_args(cpu, context, 2u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 8u)) return;
    cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_C(0x00020001) | (args[1] & 0xFFu);
}

void stronghold_user32_hle_load_icon_a(StrongholdX86CpuState *cpu)
{
    stronghold_user32_hle_load_cursor_a(cpu);
    if (cpu != NULL && cpu->exception_code == 0u)
        cpu->gpr[STRONGHOLD_X86_EAX] =
            UINT32_C(0x00030001) | (cpu->gpr[STRONGHOLD_X86_EAX] & 0xFFu);
}

void stronghold_user32_hle_post_message_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[4];
    if (cpu == NULL || !user32_read_args(cpu, context, 4u, args)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 16u))
        return;

    if ((args[0] != 0u && find_window(context, args[0]) == NULL) ||
        !queue_message(context, args[0], args[1], args[2], args[3])) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_user32_hle_post_quit_message(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = user32_context(cpu);
    uint32_t args[1];
    if (cpu == NULL || !user32_read_args(cpu, context, 1u, args)) {
        if (cpu != NULL) cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!user32_finish(cpu, context, 4u)) return;
    __atomic_store_n(&context->user32_quit_code, args[0], __ATOMIC_RELAXED);
    __atomic_store_n(&context->user32_quit_posted, true, __ATOMIC_RELEASE);
}

void stronghold_win32_hle_set_user32_key_state(
    StrongholdWin32HleContext *context,
    uint8_t key,
    int16_t state)
{
    if (context == NULL)
        return;

    const uint16_t previous = (uint16_t)__atomic_exchange_n(
        &context->user32_key_state[key], state, __ATOMIC_ACQ_REL);
    const uint16_t current = (uint16_t)state;

    const bool was_down = (previous & UINT16_C(0x8000)) != 0u;
    const bool is_down = (current & UINT16_C(0x8000)) != 0u;
    const uint32_t hwnd = __atomic_load_n(
        &context->user32_focus_hwnd, __ATOMIC_ACQUIRE);
    if (was_down == is_down || hwnd == 0u)
        return;

    const uint32_t message = is_down ? UINT32_C(0x0100) : UINT32_C(0x0101);
    const uint32_t key_lparam = is_down
        ? UINT32_C(0x00000001)
        : UINT32_C(0xC0000001);
    (void)queue_message(context, hwnd, message, key, key_lparam);
}

void stronghold_win32_hle_request_user32_quit(
    StrongholdWin32HleContext *context,
    uint32_t exit_code)
{
    if (context == NULL)
        return;
    __atomic_store_n(&context->user32_quit_code, exit_code, __ATOMIC_RELAXED);
    __atomic_store_n(&context->user32_quit_posted, true, __ATOMIC_RELEASE);
}

void stronghold_user32_hle_set_host_mouse_state(
    StrongholdWin32HleContext *context,
    int32_t x,
    int32_t y,
    uint32_t buttons)
{
    stronghold_user32_hle_set_host_mouse_state_ex(
        context, x, y, buttons, false);
}

void stronghold_user32_hle_set_host_mouse_state_ex(
    StrongholdWin32HleContext *context,
    int32_t x,
    int32_t y,
    uint32_t buttons,
    bool left_double_click)
{
    if (context == NULL)
        return;
    buttons &= 3u;
    const int32_t old_x = __atomic_exchange_n(
        &context->user32_cursor_x, x, __ATOMIC_ACQ_REL);
    const int32_t old_y = __atomic_exchange_n(
        &context->user32_cursor_y, y, __ATOMIC_ACQ_REL);
    const uint32_t old_buttons = __atomic_exchange_n(
        &context->user32_mouse_buttons, buttons, __ATOMIC_ACQ_REL);
    const uint32_t hwnd = __atomic_load_n(
        &context->user32_focus_hwnd, __ATOMIC_ACQUIRE);
    if (hwnd == 0u)
        return;

    const uint32_t packed_xy =
        ((uint32_t)(uint16_t)y << 16) | (uint32_t)(uint16_t)x;
    if (old_x != x || old_y != y)
        (void)queue_message(context, hwnd, UINT32_C(0x0200), buttons, packed_xy);
    if (((old_buttons ^ buttons) & 1u) != 0u)
        (void)queue_message(
            context, hwnd, (buttons & 1u) != 0u
                ? (left_double_click ? UINT32_C(0x0203) : UINT32_C(0x0201))
                : UINT32_C(0x0202),
            buttons, packed_xy);
    if (((old_buttons ^ buttons) & 2u) != 0u)
        (void)queue_message(
            context, hwnd, (buttons & 2u) != 0u
                ? UINT32_C(0x0204) : UINT32_C(0x0205),
            buttons, packed_xy);
}


void stronghold_user32_hle_release_host_input(
    StrongholdWin32HleContext *context)
{
    if (context == NULL)
        return;

    /* These are exactly the virtual keys driven by the console controller:
     * Escape, Enter, Space, Tab and the four arrow keys. Do not clear unrelated
     * guest keyboard state. The mouse helper emits normal WM_*BUTTONUP events. */
    static const uint8_t host_keys[] = {
        0x1Bu, 0x0Du, 0x20u, 0x09u, 0x25u, 0x26u, 0x27u, 0x28u
    };
    for (size_t i = 0u; i < sizeof(host_keys) / sizeof(host_keys[0]); ++i)
        stronghold_win32_hle_set_user32_key_state(context, host_keys[i], 0);

    const int32_t x = __atomic_load_n(
        &context->user32_cursor_x, __ATOMIC_RELAXED);
    const int32_t y = __atomic_load_n(
        &context->user32_cursor_y, __ATOMIC_RELAXED);
    stronghold_user32_hle_set_host_mouse_state(context, x, y, 0u);
}

void stronghold_user32_hle_set_host_mouse_wheel(
    StrongholdWin32HleContext *context,
    int32_t x,
    int32_t y,
    int16_t delta,
    uint32_t buttons)
{
    if (context == NULL || delta == 0)
        return;

    const uint32_t hwnd = __atomic_load_n(
        &context->user32_focus_hwnd, __ATOMIC_ACQUIRE);
    if (hwnd == 0u)
        return;

    const uint32_t wparam =
        ((uint32_t)(uint16_t)delta << 16) | (buttons & UINT32_C(0xFFFF));
    const uint32_t lparam =
        ((uint32_t)(uint16_t)y << 16) | (uint32_t)(uint16_t)x;
    (void)queue_message(
        context, hwnd, UINT32_C(0x020A), wparam, lparam);
}
