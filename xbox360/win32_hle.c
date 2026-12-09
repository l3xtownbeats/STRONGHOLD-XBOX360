#include "win32_hle.h"

#include "guest_heap.h"
#include "win32_seh.h"
#include "recomp_dispatch.h"

#if defined(STRONGHOLD_XSDK_TARGET)
#include "xsdk/kernel.h"
#endif

#include "recomp_call.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>

enum {
    HEAP_NO_SERIALIZE = 0x00000001u,
    HEAP_ZERO_MEMORY = 0x00000008u,
    MEM_COMMIT_RESERVE = 0x00003000u,
    HLE_MEM_RELEASE = 0x00008000u,
    HLE_PAGE_READONLY = 0x02u,
    HLE_PAGE_READWRITE = 0x04u,
    PAGE_EXECUTE = 0x10u,
    PAGE_EXECUTE_READ = 0x20u,
    PAGE_EXECUTE_READWRITE = 0x40u,
    GUEST_PAGE_SIZE = 0x1000u,
    DEFAULT_PRIVATE_HEAP_SIZE = 0x10000u,
    MAX_PRIVATE_HEAP_SIZE = 0x01000000u,
    STARTUP_INFO_A_SIZE = 68u,
    STARTUP_INFO_A_FLAGS_OFFSET = 44u,
    STARTUP_INFO_A_STD_INPUT_OFFSET = 56u,
    STARTUP_INFO_A_STD_OUTPUT_OFFSET = 60u,
    STARTUP_INFO_A_STD_ERROR_OFFSET = 64u,
    STARTF_USESTDHANDLES = 0x00000100u,
    HLE_EXCEPTION_NONCONTINUABLE = 0x00000001u,
    HLE_EXCEPTION_UNWINDING = 0x00000002u,
    HLE_EXCEPTION_EXIT_UNWIND = 0x00000004u,
    HLE_STATUS_UNWIND = 0xC0000027u,
    HLE_STATUS_NONCONTINUABLE_EXCEPTION = 0xC0000025u,
    HLE_STATUS_INVALID_DISPOSITION = 0xC0000026u,
    HLE_STATUS_UNHANDLED_EXCEPTION = 0xC0000144u
};

#define HLE_FILTER_CONTINUE_EXECUTION UINT32_C(0xFFFFFFFF)
#define HLE_FILTER_CONTINUE_SEARCH UINT32_C(0)
#define HLE_FILTER_EXECUTE_HANDLER UINT32_C(1)

static StrongholdWin32HleTlsThread *find_tls_thread(
    StrongholdWin32HleContext *context, uint32_t thread_id, bool create);
static uint32_t *thread_last_error(
    StrongholdWin32HleContext *context,
    StrongholdX86CpuState *cpu,
    bool create);

/* Used by early Kernel32 locale/console exports before its definition. */
static void finish_noarg_u32(
    StrongholdX86CpuState *cpu, uint32_t value);

static StrongholdWin32HleContext *get_context(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return NULL;
    return (StrongholdWin32HleContext *)cpu->host_context;
}

static void raise_guest_access_violation(StrongholdX86CpuState *cpu)
{
    if (cpu != NULL)
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
}

static bool read_stdcall_args(StrongholdX86CpuState *cpu,
                              StrongholdWin32HleContext *context,
                              uint32_t count, uint32_t *args)
{
    if (cpu == NULL || context == NULL || context->memory == NULL ||
        (count != 0u && args == NULL))
        return false;
    const uint32_t esp = cpu->gpr[STRONGHOLD_X86_ESP];
    for (uint32_t i = 0u; i < count; ++i) {
        const uint64_t address = (uint64_t)esp + 4u + (uint64_t)i * 4u;
        if (address > UINT32_MAX ||
            !stronghold_guest_read32(context->memory, (uint32_t)address,
                                     &args[i]))
            return false;
    }
    return true;
}

static bool finish_stdcall(StrongholdX86CpuState *cpu,
                           StrongholdWin32HleContext *context,
                           uint16_t argument_bytes)
{
    if (cpu == NULL || context == NULL || context->memory == NULL ||
        !stronghold_x86_ret32(cpu, context->memory, argument_bytes)) {
        raise_guest_access_violation(cpu);
        return false;
    }
    return true;
}

static StrongholdGuestHeap *resolve_heap(
    StrongholdWin32HleContext *context, uint32_t handle)
{
    if (context == NULL || handle == 0u)
        return NULL;
    if (context->process_heap != NULL &&
        handle == context->process_heap_handle)
        return context->process_heap;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_PRIVATE_HEAPS; ++i) {
        StrongholdWin32HlePrivateHeap *const slot =
            &context->private_heaps[i];
        if (slot->active && slot->handle == handle)
            return &slot->heap;
    }
    return NULL;
}

static volatile uint32_t guest_heap_metadata_lock;
static volatile uint32_t guest_tls_metadata_lock;

static void lock_metadata(volatile uint32_t *lock,
                          StrongholdWin32HleContext *context)
{
    while (__sync_lock_test_and_set(lock, 1u) != 0u) {
        if (context != NULL && context->yield != NULL)
            context->yield(context->yield_user);
        else
            __sync_synchronize();
    }
}

static void unlock_metadata(volatile uint32_t *lock)
{
    __sync_lock_release(lock);
}


static uint32_t write_guest_ascii_string(
    StrongholdWin32HleContext *context,
    uint32_t address,
    uint32_t capacity,
    const char *text)
{
    if (context == NULL || context->memory == NULL ||
        address == 0u || capacity == 0u || text == NULL)
        return 0u;
    const size_t length = strlen(text);
    const size_t copy = length < (size_t)capacity - 1u
        ? length : (size_t)capacity - 1u;
    for (size_t i = 0u; i < copy; ++i) {
        if (!stronghold_guest_write8(
                context->memory, address + (uint32_t)i,
                (uint8_t)text[i]))
            return 0u;
    }
    if (!stronghold_guest_write8(
            context->memory, address + (uint32_t)copy, 0u))
        return 0u;
    return (uint32_t)copy;
}

static bool read_guest_ascii_string(
    const StrongholdWin32HleContext *context,
    uint32_t guest_va,
    char *destination,
    size_t capacity)
{
    if (context == NULL || context->memory == NULL ||
        guest_va == 0u || destination == NULL || capacity < 2u)
        return false;
    for (size_t i = 0u; i < capacity; ++i) {
        const uint64_t address = (uint64_t)guest_va + i;
        uint8_t value = 0u;
        if (address > UINT32_MAX ||
            !stronghold_guest_read8(
                context->memory, (uint32_t)address, &value))
            return false;
        if (value == 0u) {
            destination[i] = '\0';
            return i != 0u;
        }
        if (value < 0x20u || value > 0x7Eu)
            return false;
        destination[i] = (char)value;
    }
    destination[capacity - 1u] = '\0';
    return false;
}

/* Win32 ANSI strings are byte strings, not printable ASCII. Message text may
 * contain CR/LF, tabs and CP1251 bytes; preserve every non-NUL byte and require
 * a terminator within the bounded host buffer. */
static bool read_guest_ansi_string(
    const StrongholdWin32HleContext *context,
    uint32_t guest_va,
    char *destination,
    size_t capacity)
{
    if (context == NULL || context->memory == NULL ||
        guest_va == 0u || destination == NULL || capacity < 2u)
        return false;
    for (size_t i = 0u; i < capacity; ++i) {
        const uint64_t address = (uint64_t)guest_va + i;
        uint8_t value = 0u;
        if (address > UINT32_MAX ||
            !stronghold_guest_read8(
                context->memory, (uint32_t)address, &value))
            return false;
        if (value == 0u) {
            destination[i] = '\0';
            return true;
        }
        destination[i] = (char)value;
    }
    destination[capacity - 1u] = '\0';
    return false;
}

static const char *path_basename(const char *path)
{
    const char *base = path;
    if (path == NULL)
        return NULL;
    for (const char *p = path; *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\')
            base = p + 1;
    }
    return base;
}

static bool ascii_case_equal(const char *left, const char *right)
{
    if (left == NULL || right == NULL)
        return false;
    while (*left != '\0' && *right != '\0') {
        char a = *left++;
        char b = *right++;
        if (a >= 'A' && a <= 'Z')
            a = (char)(a + ('a' - 'A'));
        if (b >= 'A' && b <= 'Z')
            b = (char)(b + ('a' - 'A'));
        if (a != b)
            return false;
    }
    return *left == '\0' && *right == '\0';
}

typedef struct {
    const char *short_name;
    const char *dll_name;
    const char *system_path;
    uint32_t handle;
} StrongholdWin32HleBuiltinModule;

static const StrongholdWin32HleBuiltinModule builtin_modules[
    STRONGHOLD_WIN32_HLE_BUILTIN_MODULE_COUNT] = {
    { "kernel32", "kernel32.dll", "C:\\Windows\\System32\\kernel32.dll",
      STRONGHOLD_WIN32_HLE_MODULE_KERNEL32 },
    { "user32", "user32.dll", "C:\\Windows\\System32\\user32.dll",
      STRONGHOLD_WIN32_HLE_MODULE_USER32 },
    { "winmm", "winmm.dll", "C:\\Windows\\System32\\winmm.dll",
      STRONGHOLD_WIN32_HLE_MODULE_WINMM },
    { "ddraw", "ddraw.dll", "C:\\Windows\\System32\\ddraw.dll",
      STRONGHOLD_WIN32_HLE_MODULE_DDRAW },
    { "gdi32", "gdi32.dll", "C:\\Windows\\System32\\gdi32.dll",
      STRONGHOLD_WIN32_HLE_MODULE_GDI32 },
    { "ntdll", "ntdll.dll", "C:\\Windows\\System32\\ntdll.dll",
      STRONGHOLD_WIN32_HLE_MODULE_NTDLL }
};

static int builtin_module_index_from_name(const char *name)
{
    if (name == NULL || name[0] == '\0' ||
        strchr(name, '/') != NULL || strchr(name, '\\') != NULL)
        return -1;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_BUILTIN_MODULE_COUNT; ++i) {
        if (ascii_case_equal(name, builtin_modules[i].short_name) ||
            ascii_case_equal(name, builtin_modules[i].dll_name))
            return (int)i;
    }
    return -1;
}

static int builtin_module_index_from_handle(
    const StrongholdWin32HleContext *context, uint32_t handle)
{
    if (context == NULL || handle == 0u)
        return -1;
    if (context->module_registry != NULL) {
        for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_BUILTIN_MODULE_COUNT; ++i) {
            if (context->builtin_module_guest_bases[i] == handle &&
                context->builtin_module_guest_bases[i] != 0u)
                return (int)i;
        }
        return -1;
    }
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_BUILTIN_MODULE_COUNT; ++i) {
        if (builtin_modules[i].handle == handle)
            return (int)i;
    }
    return -1;
}

static bool standard_handle_index(uint32_t handle_type, size_t *index)
{
    if (index == NULL)
        return false;
    if (handle_type == UINT32_C(0xFFFFFFF6)) {
        *index = 0u; /* STD_INPUT_HANDLE */
        return true;
    }
    if (handle_type == UINT32_C(0xFFFFFFF5)) {
        *index = 1u; /* STD_OUTPUT_HANDLE */
        return true;
    }
    if (handle_type == UINT32_C(0xFFFFFFF4)) {
        *index = 2u; /* STD_ERROR_HANDLE */
        return true;
    }
    return false;
}


static bool zero_guest_range(StrongholdGuestMemory *memory,
                             uint32_t address, uint32_t size)
{
    if (memory == NULL || (uint64_t)address + size > UINT64_C(0x100000000))
        return false;
    for (uint32_t i = 0u; i < size; ++i) {
        if (!stronghold_guest_write8(memory, address + i, 0u))
            return false;
    }
    return true;
}

bool stronghold_win32_hle_context_init(
    StrongholdWin32HleContext *context,
    StrongholdGuestMemory *memory)
{
    if (context == NULL || memory == NULL || memory->bytes == NULL)
        return false;
    context->memory = memory;
    context->module_registry = NULL;
    context->last_error = 0u;
    memset(context->builtin_module_guest_bases, 0,
           sizeof(context->builtin_module_guest_bases));
    context->com_init_count = 0u;
    context->main_module_base = 0u;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_BUILTIN_MODULE_COUNT; ++i)
        context->builtin_module_refcounts[i] = 1u;
    context->environment_guest_va = 0u;
    context->environment_size = 0u;
    context->environment_w_guest_va = 0u;
    context->environment_w_size = 0u;
    context->environment_w_refcount = 0u;
    memset(context->main_module_name, 0, sizeof(context->main_module_name));
    context->process_heap = NULL;
    context->process_heap_handle = 0u;
    memset(&context->heap_diagnostics, 0, sizeof(context->heap_diagnostics));
    memset(&context->tls_diagnostics, 0, sizeof(context->tls_diagnostics));
    memset(&context->fls_diagnostics, 0, sizeof(context->fls_diagnostics));
    memset(&context->proc_address_diagnostics, 0,
           sizeof(context->proc_address_diagnostics));
    memset(context->private_heaps, 0, sizeof(context->private_heaps));
    memset(context->tls_used, 0, sizeof(context->tls_used));
    memset(context->fls_used, 0, sizeof(context->fls_used));
    memset(context->fls_callbacks, 0, sizeof(context->fls_callbacks));
    memset(context->tls_threads, 0, sizeof(context->tls_threads));
    memset(context->critical_sections, 0, sizeof(context->critical_sections));
    context->yield = NULL;
    context->yield_user = NULL;
    context->delay_ms = NULL;
    context->delay_user = NULL;
    context->handle_ops_user = NULL;
    context->close_handle = NULL;
    context->set_std_handle = NULL;
    context->write_console = NULL;
    context->write_console_user = NULL;
    memset(context->file_handles, 0, sizeof(context->file_handles));
    memset(context->find_handles, 0, sizeof(context->find_handles));
    context->next_find_guest_handle = UINT32_C(0xE3000000);
    context->find_first = NULL;
    context->find_next = NULL;
    context->find_close = NULL;
    context->find_ops_user = NULL;
    context->open_file = NULL;
    context->read_file = NULL;
    context->write_file = NULL;
    context->set_file_size = NULL;
    context->flush_file = NULL;
    context->close_file = NULL;
    context->file_ops_user = NULL;
    memset(context->standard_handles, 0, sizeof(context->standard_handles));
    memset(context->standard_handle_valid, 0,
           sizeof(context->standard_handle_valid));
    memset(context->startup_standard_handles, 0,
           sizeof(context->startup_standard_handles));
    memset(context->startup_standard_handle_valid, 0,
           sizeof(context->startup_standard_handle_valid));
    context->clock_read = NULL;
    context->clock_user = NULL;
    context->invoke_guest_timer = NULL;
    context->timer_user = NULL;
    memset(context->timers, 0, sizeof(context->timers));
    memset(context->period_refcounts, 0, sizeof(context->period_refcounts));
    context->next_timer_id = 1u;
    memset(context->user32_classes, 0, sizeof(context->user32_classes));
    memset(context->user32_windows, 0, sizeof(context->user32_windows));
    memset(context->user32_messages, 0, sizeof(context->user32_messages));
    context->user32_message_head = 0u;
    context->user32_message_count = 0u;
    context->user32_message_lock = 0u;
    context->user32_mouse_buttons = 0u;
    context->user32_next_atom = 1u;
    context->user32_next_hwnd = UINT32_C(0xF1000001);
    context->user32_focus_hwnd = 0u;
    context->user32_active_hwnd = 0u;
    context->user32_cursor_x = 0;
    context->user32_cursor_y = 0;
    memset(context->user32_key_state, 0, sizeof(context->user32_key_state));
    context->user32_quit_posted = false;
    context->user32_quit_code = 0u;
    return true;
}

bool stronghold_win32_hle_attach_process_heap(
    StrongholdWin32HleContext *context,
    StrongholdGuestHeap *heap,
    uint32_t guest_handle)
{
    if (context == NULL || context->memory == NULL || heap == NULL ||
        heap->memory != context->memory || heap->blocks == NULL ||
        heap->block_capacity == 0u || guest_handle == 0u)
        return false;
    context->process_heap = heap;
    context->process_heap_handle = guest_handle;
    memset(context->private_heaps, 0, sizeof(context->private_heaps));
    return true;
}

void stronghold_win32_hle_set_delay_ms(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleDelayMs delay_ms,
    void *user)
{
    if (context == NULL)
        return;
    context->delay_ms = delay_ms;
    context->delay_user = user;
}

void stronghold_win32_hle_set_yield(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleYield yield,
    void *user)
{
    if (context == NULL)
        return;
    context->yield = yield;
    context->yield_user = user;
}

void stronghold_win32_hle_set_handle_ops(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleCloseHandle close_handle,
    StrongholdWin32HleSetStdHandle set_std_handle,
    void *user)
{
    if (context == NULL)
        return;
    context->close_handle = close_handle;
    context->set_std_handle = set_std_handle;
    context->handle_ops_user = user;
}

void stronghold_win32_hle_set_console_write(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleWriteConsole write_console,
    void *user)
{
    if (context == NULL)
        return;
    context->write_console = write_console;
    context->write_console_user = user;
}

void stronghold_win32_hle_set_message_box(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleMessageBoxA message_box_a,
    void *user)
{
    if (context == NULL)
        return;
    context->message_box_a = message_box_a;
    context->message_box_user = user;
}


void stronghold_win32_hle_set_standard_handles(
    StrongholdWin32HleContext *context,
    uint32_t input_handle,
    uint32_t output_handle,
    uint32_t error_handle)
{
    if (context == NULL)
        return;
    lock_metadata(&guest_tls_metadata_lock, context);
    context->standard_handles[0] = input_handle;
    context->standard_handles[1] = output_handle;
    context->standard_handles[2] = error_handle;
    context->standard_handle_valid[0] = true;
    context->standard_handle_valid[1] = true;
    context->standard_handle_valid[2] = true;
    context->startup_standard_handles[0] = input_handle;
    context->startup_standard_handles[1] = output_handle;
    context->startup_standard_handles[2] = error_handle;
    context->startup_standard_handle_valid[0] = true;
    context->startup_standard_handle_valid[1] = true;
    context->startup_standard_handle_valid[2] = true;
    unlock_metadata(&guest_tls_metadata_lock);
}


bool stronghold_win32_hle_set_main_module(
    StrongholdWin32HleContext *context,
    uint32_t guest_base,
    const char *module_name)
{
    static const char virtual_root[] = "game:\\";
    if (context == NULL || guest_base == 0u || module_name == NULL)
        return false;
    const char *const basename = path_basename(module_name);
    if (basename == NULL || basename[0] == '\0')
        return false;

    size_t length = 0u;
    while (basename[length] != '\0') {
        const unsigned char value = (unsigned char)basename[length];
        if (value < 0x20u || value > 0x7Eu ||
            length + 1u >= sizeof(context->main_module_name) ||
            sizeof(virtual_root) - 1u + length + 1u >=
                sizeof(context->main_module_path))
            return false;
        ++length;
    }

    lock_metadata(&guest_tls_metadata_lock, context);
    memcpy(context->main_module_name, basename, length + 1u);
    memcpy(context->main_module_path, virtual_root, sizeof(virtual_root) - 1u);
    memcpy(context->main_module_path + sizeof(virtual_root) - 1u,
           basename, length + 1u);
    context->main_module_base = guest_base;
    unlock_metadata(&guest_tls_metadata_lock);
    return true;
}

void stronghold_win32_hle_set_file_ops(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleOpenFile open_file,
    StrongholdWin32HleReadFile read_file,
    StrongholdWin32HleWriteFile write_file,
    StrongholdWin32HleSetFileSize set_file_size,
    StrongholdWin32HleFlushFile flush_file,
    StrongholdWin32HleCloseFile close_file,
    void *user)
{
    if (context == NULL)
        return;
    context->open_file = open_file;
    context->read_file = read_file;
    context->write_file = write_file;
    context->set_file_size = set_file_size;
    context->flush_file = flush_file;
    context->close_file = close_file;
    context->file_ops_user = user;
}

void stronghold_win32_hle_set_path_exists(
    StrongholdWin32HleContext *context,
    StrongholdWin32HlePathExists path_exists,
    void *user)
{
    if (context == NULL)
        return;
    context->path_exists = path_exists;
    context->path_exists_user = user;
}

void stronghold_win32_hle_set_create_directory(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleCreateDirectory create_directory,
    void *user)
{
    if (context == NULL)
        return;
    context->create_directory = create_directory;
    context->create_directory_user = user;
}

void stronghold_win32_hle_set_find_ops(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleFindFirst find_first,
    StrongholdWin32HleFindNext find_next,
    StrongholdWin32HleFindClose find_close,
    void *user)
{
    if (context == NULL)
        return;
    context->find_first = find_first;
    context->find_next = find_next;
    context->find_close = find_close;
    context->find_ops_user = user;
}

bool stronghold_win32_hle_set_builtin_module_guest_base(
    StrongholdWin32HleContext *context,
    const char *module_name,
    uint32_t guest_base)
{
    if (context == NULL || context->module_registry == NULL ||
        context->memory == NULL || module_name == NULL || guest_base == 0u)
        return false;
    const int index = builtin_module_index_from_name(module_name);
    if (index < 0)
        return false;
    const StrongholdPe32Image *const image =
        stronghold_guest_module_find(context->module_registry, module_name);
    if (image == NULL || image->image_base != guest_base ||
        !stronghold_guest_memory_contains(context->memory, guest_base, 1u))
        return false;
    lock_metadata(&guest_tls_metadata_lock, context);
    context->builtin_module_guest_bases[(size_t)index] = guest_base;
    unlock_metadata(&guest_tls_metadata_lock);
    return true;
}

void stronghold_win32_hle_set_clock(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleClockRead clock_read,
    void *clock_user,
    StrongholdWin32HleInvokeGuestTimer invoke_guest_timer,
    void *timer_user)
{
    if (context == NULL)
        return;
    context->clock_read = clock_read;
    context->clock_user = clock_user;
    context->invoke_guest_timer = invoke_guest_timer;
    context->timer_user = timer_user;
}


static StrongholdWin32HleFileHandle *find_file_handle(
    StrongholdWin32HleContext *context,
    uint32_t guest_handle)
{
    if (context == NULL || guest_handle == 0u)
        return NULL;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_FILE_HANDLES; ++i) {
        StrongholdWin32HleFileHandle *const file = &context->file_handles[i];
        if (file->active && file->guest_handle == guest_handle)
            return file;
    }
    return NULL;
}

static StrongholdWin32HleFileHandle *allocate_file_handle(
    StrongholdWin32HleContext *context)
{
    if (context == NULL)
        return NULL;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_FILE_HANDLES; ++i) {
        if (!context->file_handles[i].active)
            return &context->file_handles[i];
    }
    return NULL;
}

static StrongholdWin32HleFindHandle *find_find_handle(
    StrongholdWin32HleContext *context, uint32_t guest_handle)
{
    if (context == NULL || guest_handle == 0u)
        return NULL;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_FIND_HANDLES; ++i) {
        StrongholdWin32HleFindHandle *const find = &context->find_handles[i];
        if (find->active && find->guest_handle == guest_handle)
            return find;
    }
    return NULL;
}

static StrongholdWin32HleFindHandle *allocate_find_handle(
    StrongholdWin32HleContext *context)
{
    if (context == NULL)
        return NULL;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_FIND_HANDLES; ++i) {
        if (!context->find_handles[i].active)
            return &context->find_handles[i];
    }
    return NULL;
}

static bool allocate_guest_find_handle(
    StrongholdWin32HleContext *context, uint32_t *guest_handle)
{
    if (context == NULL || guest_handle == NULL)
        return false;
    if (context->next_find_guest_handle < UINT32_C(0xE3000000))
        context->next_find_guest_handle = UINT32_C(0xE3000000);
    if (context->next_find_guest_handle > UINT32_MAX - 4u)
        return false;
    *guest_handle = context->next_find_guest_handle;
    context->next_find_guest_handle += 4u;
    return true;
}

static bool write_win32_find_data_a(
    StrongholdWin32HleContext *context,
    uint32_t guest_address,
    const StrongholdWin32HleFindData *data)
{
    enum {
        WIN32_FIND_DATAA_BYTES = 320u,
        WIN32_FIND_DATAA_NAME_OFFSET = 44u,
        WIN32_FIND_DATAA_ALT_NAME_OFFSET = 304u
    };
    uint8_t bytes[WIN32_FIND_DATAA_BYTES] = {0};
    size_t name_length = 0u;
    if (context == NULL || context->memory == NULL || data == NULL ||
        guest_address == 0u)
        return false;
    while (name_length < sizeof(data->file_name) &&
           data->file_name[name_length] != '\0')
        ++name_length;
    if (name_length == 0u || name_length >= sizeof(data->file_name))
        return false;

    /* WIN32_FIND_DATAA is an x86, little-endian 320-byte structure. */
    const uint32_t attributes = data->file_attributes;
    const uint32_t creation_low = (uint32_t)data->creation_time;
    const uint32_t creation_high = (uint32_t)(data->creation_time >> 32);
    const uint32_t access_low = (uint32_t)data->last_access_time;
    const uint32_t access_high = (uint32_t)(data->last_access_time >> 32);
    const uint32_t write_low = (uint32_t)data->last_write_time;
    const uint32_t write_high = (uint32_t)(data->last_write_time >> 32);
    const uint32_t size_high = (uint32_t)(data->file_size >> 32);
    const uint32_t size_low = (uint32_t)data->file_size;
    const uint32_t words[] = {
        attributes, creation_low, creation_high,
        access_low, access_high, write_low, write_high,
        size_high, size_low
    };
    const uint32_t offsets[] = {0u,4u,8u,12u,16u,20u,24u,28u,32u};
    for (size_t i = 0u; i < sizeof(words) / sizeof(words[0]); ++i) {
        const uint32_t v = words[i];
        const uint32_t o = offsets[i];
        bytes[o] = (uint8_t)v;
        bytes[o + 1u] = (uint8_t)(v >> 8);
        bytes[o + 2u] = (uint8_t)(v >> 16);
        bytes[o + 3u] = (uint8_t)(v >> 24);
    }
    memcpy(bytes + WIN32_FIND_DATAA_NAME_OFFSET,
           data->file_name, name_length + 1u);
    return stronghold_guest_write_bytes(
        context->memory, guest_address, bytes, sizeof(bytes));
}

static void set_thread_last_error_value(
    StrongholdWin32HleContext *context,
    StrongholdX86CpuState *cpu,
    uint32_t error)
{
    if (context == NULL || cpu == NULL)
        return;
    lock_metadata(&guest_tls_metadata_lock, context);
    uint32_t *const slot = thread_last_error(context, cpu, true);
    if (slot != NULL)
        *slot = error;
    else
        context->last_error = error;
    unlock_metadata(&guest_tls_metadata_lock);
}

static bool is_path_separator(char value)
{
    return value == '/' || value == '\\';
}

static bool append_file_path_components(
    const char *source,
    char *destination,
    size_t capacity,
    size_t *used,
    size_t component_starts[64],
    size_t *component_count)
{
    const char *cursor = source;
    while (*cursor != '\0') {
        while (is_path_separator(*cursor))
            ++cursor;
        if (*cursor == '\0')
            break;

        const char *const component = cursor;
        while (*cursor != '\0' && !is_path_separator(*cursor)) {
            const unsigned char value = (unsigned char)*cursor;
            if (value < 0x20u || value == ':')
                return false;
            ++cursor;
        }
        const size_t length = (size_t)(cursor - component);
        if (length == 1u && component[0] == '.')
            continue;
        if (length == 2u && component[0] == '.' && component[1] == '.') {
            if (*component_count == 0u)
                return false;
            *used = component_starts[--(*component_count)];
            destination[*used] = '\0';
            continue;
        }
        if (length == 0u || length > 255u || *component_count >= 64u)
            return false;

        const size_t previous = *used;
        if (*used > 6u) {
            if (*used + 1u >= capacity)
                return false;
            destination[(*used)++] = '/';
        }
        if (length >= capacity - *used)
            return false;
        memcpy(destination + *used, component, length);
        *used += length;
        destination[*used] = '\0';
        component_starts[(*component_count)++] = previous;
    }
    return true;
}

/* Resolve DOS-style absolute and relative paths into the title's game:/ VFS.
 * Current-directory-relative paths are anchored at the bounded guest CWD;
 * traversal above the title root and foreign drive letters are rejected. */
static bool normalize_guest_file_path(
    StrongholdWin32HleContext *context,
    const char *source,
    char *destination,
    size_t capacity)
{
    static const char title_root[] = "game:/";
    char current_directory[STRONGHOLD_WIN32_HLE_MAX_MODULE_PATH] = {0};
    size_t component_starts[64] = {0};
    size_t component_count = 0u;
    size_t used = sizeof(title_root) - 1u;
    const char *relative_source = source;

    if (context == NULL || source == NULL || destination == NULL ||
        capacity < sizeof(title_root) || source[0] == '\0')
        return false;

    (void)memcpy(destination, title_root, sizeof(title_root));
    lock_metadata(&guest_tls_metadata_lock, context);
    const bool has_current_directory = context->current_directory_valid;
    if (has_current_directory)
        (void)memcpy(current_directory, context->current_directory,
                     sizeof(current_directory));
    unlock_metadata(&guest_tls_metadata_lock);

    const size_t source_length = strlen(source);
    const bool has_game_prefix =
        source_length >= 5u &&
        (source[0] == 'g' || source[0] == 'G') &&
        (source[1] == 'a' || source[1] == 'A') &&
        (source[2] == 'm' || source[2] == 'M') &&
        (source[3] == 'e' || source[3] == 'E') &&
        source[4] == ':';
    if (has_game_prefix) {
        if (!is_path_separator(source[5]))
            return false; /* Reject drive-relative game:foo paths. */
        relative_source = source + 6u;
    } else if (is_path_separator(source[0])) {
        relative_source = source + 1u; /* Root-relative to game:/ */
    } else {
        const char *const base = has_current_directory
            ? current_directory : "game:\\";
        if (base[0] != 'g' && base[0] != 'G')
            return false;
        if (!((base[0] == 'g' || base[0] == 'G') &&
              (base[1] == 'a' || base[1] == 'A') &&
              (base[2] == 'm' || base[2] == 'M') &&
              (base[3] == 'e' || base[3] == 'E') &&
              base[4] == ':' && is_path_separator(base[5])))
            return false;
        if (!append_file_path_components(
                base + 6u, destination, capacity, &used,
                component_starts, &component_count))
            return false;
    }

    return append_file_path_components(
        relative_source, destination, capacity, &used,
        component_starts, &component_count);
}

static bool read_guest_file_path(
    StrongholdWin32HleContext *context,
    uint32_t guest_address,
    char *destination,
    size_t capacity,
    StrongholdX86CpuState *cpu)
{
    char source[STRONGHOLD_WIN32_HLE_MAX_FILE_PATH];
    if (context == NULL || context->memory == NULL ||
        destination == NULL || capacity == 0u)
        return false;

    for (size_t i = 0u; i < sizeof(source); ++i) {
        uint8_t value = 0u;
        if ((uint64_t)guest_address + i > UINT32_MAX ||
            !stronghold_guest_read8(
                context->memory, guest_address + (uint32_t)i, &value)) {
            raise_guest_access_violation(cpu);
            return false;
        }
        if (value == 0u) {
            source[i] = '\0';
            if (!normalize_guest_file_path(
                    context, source, destination, capacity)) {
                set_thread_last_error_value(context, cpu, 5u); /* ERROR_ACCESS_DENIED */
                return false;
            }
            return true;
        }
        if (value < 0x20u) {
            set_thread_last_error_value(context, cpu, 87u);
            return false;
        }
        source[i] = (char)value;
    }
    set_thread_last_error_value(context, cpu, 206u); /* ERROR_FILENAME_EXCED_RANGE */
    return false;
}

static void return_file_failure(
    StrongholdWin32HleContext *context,
    StrongholdX86CpuState *cpu,
    uint32_t error,
    uint32_t return_value)
{
    set_thread_last_error_value(context, cpu, error != 0u ? error : 1u);
    if (cpu != NULL)
        cpu->gpr[STRONGHOLD_X86_EAX] = return_value;
}

/* CreateFileA: platform policy stays behind injected operations. The guest
 * receives a bounded synthetic HANDLE; the backend keeps the real Xenon
 * kernel handle in its opaque namespace. */
void stronghold_win32_hle_create_file_a(StrongholdX86CpuState *cpu)
{
    enum { GENERIC_WRITE_ACCESS = 0x40000000u, INVALID_HANDLE = UINT32_MAX };
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[7];
    char path[STRONGHOLD_WIN32_HLE_MAX_FILE_PATH];
    uint32_t backend_handle = 0u;
    uint32_t error = 120u; /* ERROR_CALL_NOT_IMPLEMENTED */
    uint64_t size = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 7u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 28u))
        return;
    if (!read_guest_file_path(
            context, args[0], path, sizeof(path), cpu)) {
        if (cpu->exception_code == 0u)
            cpu->gpr[STRONGHOLD_X86_EAX] = INVALID_HANDLE;
        return;
    }

    /* SECURITY_ATTRIBUTES and template handles are not used by the original
     * single-process game loader; reject non-null template handles. */
    if (args[3] != 0u || args[6] != 0u ||
        args[4] < 1u || args[4] > 5u) {
        return_file_failure(context, cpu, 87u, INVALID_HANDLE);
        return;
    }
    if (context->open_file == NULL || context->close_file == NULL ||
        !context->open_file(
            context->file_ops_user, path, args[1], args[2],
            args[4], args[5], &backend_handle, &size, &error) ||
        backend_handle == 0u) {
        return_file_failure(context, cpu, error, INVALID_HANDLE);
        return;
    }

    StrongholdWin32HleFileHandle *const slot =
        allocate_file_handle(context);
    if (slot == NULL) {
        uint32_t close_error = 0u;
        if (context->close_file != NULL)
            (void)context->close_file(
                context->file_ops_user, backend_handle, &close_error);
        return_file_failure(context, cpu, 8u, INVALID_HANDLE); /* ERROR_NOT_ENOUGH_MEMORY */
        return;
    }

    const size_t slot_index = (size_t)(slot - context->file_handles);
    const uint32_t guest_handle =
        UINT32_C(0xE1000000) + (uint32_t)(slot_index * 4u);
    *slot = (StrongholdWin32HleFileHandle){
        .guest_handle = guest_handle,
        .backend_handle = backend_handle,
        .size = size,
        .position = 0u,
        .writable = (args[1] & GENERIC_WRITE_ACCESS) != 0u,
        .active = true
    };
    cpu->gpr[STRONGHOLD_X86_EAX] = guest_handle;
}

void stronghold_win32_hle_read_file(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[5];
    uint8_t *temporary = NULL;
    size_t bytes_read = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 5u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 20u))
        return;

    StrongholdWin32HleFileHandle *const file =
        find_file_handle(context, args[0]);
    if (file == NULL) {
        return_file_failure(context, cpu, 6u, 0u); /* ERROR_INVALID_HANDLE */
        return;
    }
    if (args[4] != 0u) {
        return_file_failure(context, cpu, 50u, 0u); /* ERROR_NOT_SUPPORTED: async I/O */
        return;
    }
    if (args[3] == 0u || args[2] > STRONGHOLD_WIN32_HLE_MAX_FILE_TRANSFER) {
        return_file_failure(context, cpu, 87u, 0u);
        return;
    }

    if (args[2] != 0u) {
        if (context->read_file == NULL) {
            return_file_failure(context, cpu, 120u, 0u);
            return;
        }
        temporary = (uint8_t *)malloc((size_t)args[2]);
        if (temporary == NULL) {
            return_file_failure(context, cpu, 8u, 0u);
            return;
        }
        uint32_t error = 0u;
        if (!context->read_file(
                context->file_ops_user, file->backend_handle,
                file->position, temporary, (size_t)args[2],
                &bytes_read, &error) ||
            bytes_read > (size_t)args[2]) {
            free(temporary);
            return_file_failure(context, cpu, error, 0u);
            return;
        }
        if (bytes_read != 0u &&
            !stronghold_guest_write_bytes(
                context->memory, args[1], temporary, bytes_read)) {
            free(temporary);
            raise_guest_access_violation(cpu);
            return;
        }
        free(temporary);
    }
    if (bytes_read > UINT32_MAX ||
        file->position > UINT64_MAX - (uint64_t)bytes_read ||
        !stronghold_guest_write32(
            context->memory, args[3], (uint32_t)bytes_read)) {
        raise_guest_access_violation(cpu);
        return;
    }
    file->position += (uint64_t)bytes_read;
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_write_file(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[5];
    uint8_t *temporary = NULL;
    size_t bytes_written = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 5u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 20u))
        return;

    StrongholdWin32HleFileHandle *const file =
        find_file_handle(context, args[0]);
    if (file == NULL) {
        return_file_failure(context, cpu, 6u, 0u);
        return;
    }
    if (!file->writable) {
        return_file_failure(context, cpu, 5u, 0u); /* ERROR_ACCESS_DENIED */
        return;
    }
    if (args[4] != 0u) {
        return_file_failure(context, cpu, 50u, 0u);
        return;
    }
    if (args[3] == 0u || args[2] > STRONGHOLD_WIN32_HLE_MAX_FILE_TRANSFER) {
        return_file_failure(context, cpu, 87u, 0u);
        return;
    }

    if (args[2] != 0u) {
        if (context->write_file == NULL) {
            return_file_failure(context, cpu, 120u, 0u);
            return;
        }
        temporary = (uint8_t *)malloc((size_t)args[2]);
        if (temporary == NULL) {
            return_file_failure(context, cpu, 8u, 0u);
            return;
        }
        if (!stronghold_guest_read_bytes(
                context->memory, args[1], temporary, (size_t)args[2])) {
            free(temporary);
            raise_guest_access_violation(cpu);
            return;
        }
        uint32_t error = 0u;
        if (!context->write_file(
                context->file_ops_user, file->backend_handle,
                file->position, temporary, (size_t)args[2],
                &bytes_written, &error) ||
            bytes_written > (size_t)args[2]) {
            free(temporary);
            return_file_failure(context, cpu, error, 0u);
            return;
        }
        free(temporary);
    }
    if (bytes_written > UINT32_MAX ||
        file->position > UINT64_MAX - (uint64_t)bytes_written ||
        !stronghold_guest_write32(
            context->memory, args[3], (uint32_t)bytes_written)) {
        raise_guest_access_violation(cpu);
        return;
    }
    file->position += (uint64_t)bytes_written;
    if (file->position > file->size)
        file->size = file->position;
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}


/* WriteConsoleA accepts only configured stdout/stderr handles. The
 * platform-injected sink never receives a guest virtual address. */
void stronghold_win32_hle_write_console_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[5];
    uint8_t *temporary = NULL;
    size_t characters_written = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 5u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 20u))
        return;
    if (args[3] == 0u || args[4] != 0u ||
        args[2] > STRONGHOLD_WIN32_HLE_MAX_FILE_TRANSFER ||
        (args[2] != 0u && args[1] == 0u)) {
        return_file_failure(context, cpu, 87u, 0u);
        return;
    }

    bool is_output_handle = false;
    lock_metadata(&guest_tls_metadata_lock, context);
    for (size_t i = 1u; i < STRONGHOLD_WIN32_HLE_STANDARD_HANDLE_COUNT; ++i) {
        if (context->standard_handle_valid[i] &&
            context->standard_handles[i] == args[0]) {
            is_output_handle = true;
            break;
        }
    }
    unlock_metadata(&guest_tls_metadata_lock);
    if (!is_output_handle || find_file_handle(context, args[0]) != NULL) {
        return_file_failure(context, cpu, 6u, 0u);
        return;
    }
    if (!stronghold_guest_write32(context->memory, args[3], 0u)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (args[2] == 0u) {
        set_thread_last_error_value(context, cpu, 0u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
        return;
    }
    if (context->write_console == NULL) {
        return_file_failure(context, cpu, 120u, 0u);
        return;
    }

    temporary = (uint8_t *)malloc((size_t)args[2]);
    if (temporary == NULL) {
        return_file_failure(context, cpu, 8u, 0u);
        return;
    }
    if (!stronghold_guest_read_bytes(
            context->memory, args[1], temporary, (size_t)args[2])) {
        free(temporary);
        raise_guest_access_violation(cpu);
        return;
    }

    uint32_t error = 31u;
    const bool success = context->write_console(
        context->write_console_user, args[0], temporary,
        (size_t)args[2], &characters_written, &error);
    free(temporary);
    if (!success) {
        return_file_failure(context, cpu, error, 0u);
        return;
    }
    if (characters_written > (size_t)args[2]) {
        return_file_failure(context, cpu, 13u, 0u);
        return;
    }
    if (characters_written > UINT32_MAX ||
        !stronghold_guest_write32(
            context->memory, args[3], (uint32_t)characters_written)) {
        raise_guest_access_violation(cpu);
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}


void stronghold_win32_hle_set_file_pointer(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[4];
    uint32_t high_word = 0u;
    int64_t distance = 0;
    uint64_t base = 0u;
    uint64_t new_position = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 4u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (args[2] != 0u &&
        !stronghold_guest_read32(context->memory, args[2], &high_word)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 16u))
        return;

    StrongholdWin32HleFileHandle *const file =
        find_file_handle(context, args[0]);
    if (file == NULL) {
        return_file_failure(context, cpu, 6u, UINT32_MAX);
        return;
    }
    if (args[3] == 0u)
        base = 0u;
    else if (args[3] == 1u)
        base = file->position;
    else if (args[3] == 2u)
        base = file->size;
    else {
        return_file_failure(context, cpu, 87u, UINT32_MAX);
        return;
    }

    if (args[2] == 0u) {
        distance = (int64_t)(int32_t)args[1];
    } else {
        const uint64_t bits =
            ((uint64_t)high_word << 32) | (uint64_t)args[1];
        memcpy(&distance, &bits, sizeof(distance));
    }

    if (distance < 0) {
        const uint64_t magnitude =
            (uint64_t)(-(distance + 1)) + 1u;
        if (magnitude > base) {
            return_file_failure(context, cpu, 87u, UINT32_MAX);
            return;
        }
        new_position = base - magnitude;
    } else {
        const uint64_t delta = (uint64_t)distance;
        if (delta > UINT64_MAX - base) {
            return_file_failure(context, cpu, 87u, UINT32_MAX);
            return;
        }
        new_position = base + delta;
    }

    if (args[2] != 0u &&
        !stronghold_guest_write32(
            context->memory, args[2], (uint32_t)(new_position >> 32))) {
        raise_guest_access_violation(cpu);
        return;
    }
    file->position = new_position;
    cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)new_position;
}

void stronghold_win32_hle_set_end_of_file(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    StrongholdWin32HleFileHandle *const file =
        find_file_handle(context, args[0]);
    if (file == NULL) {
        return_file_failure(context, cpu, 6u, 0u);
        return;
    }
    if (!file->writable || context->set_file_size == NULL) {
        return_file_failure(context, cpu, file->writable ? 120u : 5u, 0u);
        return;
    }
    uint32_t error = 0u;
    if (!context->set_file_size(
            context->file_ops_user, file->backend_handle,
            file->position, &error)) {
        return_file_failure(context, cpu, error, 0u);
        return;
    }
    file->size = file->position;
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_flush_file_buffers(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    StrongholdWin32HleFileHandle *const file =
        find_file_handle(context, args[0]);
    if (file == NULL) {
        return_file_failure(context, cpu, 6u, 0u);
        return;
    }
    if (context->flush_file == NULL) {
        return_file_failure(context, cpu, 120u, 0u);
        return;
    }
    uint32_t error = 0u;
    const bool success = context->flush_file(
        context->file_ops_user, file->backend_handle, &error);
    if (!success) {
        return_file_failure(context, cpu, error, 0u);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_get_file_type(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    if (find_file_handle(context, args[0]) == NULL) {
        return_file_failure(context, cpu, 6u, 0u);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u; /* FILE_TYPE_DISK */
}

static StrongholdWin32HleMutexHandle *find_mutex_handle(
    StrongholdWin32HleContext *context,
    uint32_t guest_handle)
{
    if (context == NULL || guest_handle == 0u)
        return NULL;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_MUTEX_HANDLES; ++i) {
        if (context->mutex_handles[i].active &&
            context->mutex_handles[i].guest_handle == guest_handle)
            return &context->mutex_handles[i];
    }
    return NULL;
}

void stronghold_win32_hle_create_mutex_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[3];
    char requested[STRONGHOLD_WIN32_HLE_MAX_MUTEX_NAME] = {0};
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 3u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (args[2] != 0u &&
        !read_guest_ascii_string(context, args[2], requested, sizeof(requested))) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 12u))
        return;

    if (requested[0] != '\0') {
        for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_MUTEX_HANDLES; ++i) {
            StrongholdWin32HleMutexHandle *const existing = &context->mutex_handles[i];
            if (existing->active && existing->named &&
                ascii_case_equal(existing->name, requested)) {
                set_thread_last_error_value(context, cpu, 183u);
                cpu->gpr[STRONGHOLD_X86_EAX] = existing->guest_handle;
                return;
            }
        }
    }

    StrongholdWin32HleMutexHandle *slot = NULL;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_MUTEX_HANDLES; ++i) {
        if (!context->mutex_handles[i].active) {
            slot = &context->mutex_handles[i];
            break;
        }
    }
    if (slot == NULL) {
        set_thread_last_error_value(context, cpu, 8u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    if (context->next_mutex_guest_handle < UINT32_C(0xE2000000))
        context->next_mutex_guest_handle = UINT32_C(0xE2000000);
    const uint32_t guest_handle = context->next_mutex_guest_handle;
    context->next_mutex_guest_handle += 4u;
    *slot = (StrongholdWin32HleMutexHandle){0};
    slot->guest_handle = guest_handle;
    slot->named = requested[0] != '\0';
    if (slot->named)
        (void)snprintf(slot->name, sizeof(slot->name), "%s", requested);
    slot->active = true;
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = guest_handle;
}

void stronghold_win32_hle_message_box_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[4];
    char text[512] = {0};
    char caption[256] = {0};
    uint32_t result = 0u;
    uint32_t error = 120u;
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 4u, args) ||
        (args[1] != 0u &&
         !read_guest_ansi_string(context, args[1], text, sizeof(text))) ||
        (args[2] != 0u &&
         !read_guest_ansi_string(context, args[2], caption, sizeof(caption)))) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 16u))
        return;
    if (context->message_box_a != NULL) {
        if (!context->message_box_a(
                context->message_box_user, args[0], text, caption,
                args[3], &result, &error)) {
            set_thread_last_error_value(context, cpu, error != 0u ? error : 120u);
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
            return;
        }
        set_thread_last_error_value(context, cpu, 0u);
        cpu->gpr[STRONGHOLD_X86_EAX] = result;
        return;
    }
    set_thread_last_error_value(context, cpu, 120u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_win32_hle_close_handle(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    uint32_t error = 6u; /* ERROR_INVALID_HANDLE */
    StrongholdWin32HleFileHandle *const file =
        find_file_handle(context, args[0]);
    StrongholdWin32HleMutexHandle *const mutex =
        find_mutex_handle(context, args[0]);
    bool success = false;
    if (file != NULL) {
        success = context->close_file != NULL &&
            context->close_file(
                context->file_ops_user, file->backend_handle, &error);
        if (success)
            memset(file, 0, sizeof(*file));
    } else if (mutex != NULL) {
        memset(mutex, 0, sizeof(*mutex));
        success = true;
    } else {
        success = context->close_handle != NULL &&
            context->close_handle(context->handle_ops_user, args[0], &error);
    }
    if (!success) {
        lock_metadata(&guest_tls_metadata_lock, context);
        *thread_last_error(context, cpu, true) =
            error != 0u ? error : 6u;
        unlock_metadata(&guest_tls_metadata_lock);
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = success ? 1u : 0u;
}

void stronghold_win32_hle_set_std_handle(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;

    size_t index = 0u;
    const bool valid_type = standard_handle_index(args[0], &index);
    uint32_t error = valid_type ? 120u : 87u;
    bool success = valid_type && context->set_std_handle != NULL &&
        context->set_std_handle(
            context->handle_ops_user, args[0], args[1], &error);
    if (success) {
        lock_metadata(&guest_tls_metadata_lock, context);
        context->standard_handles[index] = args[1];
        context->standard_handle_valid[index] = true;
        unlock_metadata(&guest_tls_metadata_lock);
    } else {
        lock_metadata(&guest_tls_metadata_lock, context);
        *thread_last_error(context, cpu, true) =
            error != 0u ? error : 87u; /* ERROR_INVALID_PARAMETER fallback */
        unlock_metadata(&guest_tls_metadata_lock);
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = success ? 1u : 0u;
}

void stronghold_win32_hle_get_std_handle(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    size_t index = 0u;
    uint32_t result = 0u; /* No configured standard handle: NULL. */
    if (!standard_handle_index(args[0], &index)) {
        result = UINT32_MAX; /* INVALID_HANDLE_VALUE */
        lock_metadata(&guest_tls_metadata_lock, context);
        *thread_last_error(context, cpu, true) = 87u;
        unlock_metadata(&guest_tls_metadata_lock);
    } else {
        lock_metadata(&guest_tls_metadata_lock, context);
        if (context->standard_handle_valid[index])
            result = context->standard_handles[index];
        unlock_metadata(&guest_tls_metadata_lock);
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}


void stronghold_win32_hle_get_startup_info_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    uint32_t startup_handles[STRONGHOLD_WIN32_HLE_STANDARD_HANDLE_COUNT] = {0u};
    bool have_all_startup_handles = false;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args) ||
        args[0] == 0u) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!zero_guest_range(context->memory, args[0], STARTUP_INFO_A_SIZE) ||
        !stronghold_guest_write32(context->memory, args[0],
                                  STARTUP_INFO_A_SIZE)) {
        raise_guest_access_violation(cpu);
        return;
    }

    lock_metadata(&guest_tls_metadata_lock, context);
    have_all_startup_handles =
        context->startup_standard_handle_valid[0] &&
        context->startup_standard_handle_valid[1] &&
        context->startup_standard_handle_valid[2];
    if (have_all_startup_handles) {
        memcpy(startup_handles, context->startup_standard_handles,
               sizeof(startup_handles));
    }
    unlock_metadata(&guest_tls_metadata_lock);

    if (have_all_startup_handles &&
        (!stronghold_guest_write32(
             context->memory, args[0] + STARTUP_INFO_A_FLAGS_OFFSET,
             STARTF_USESTDHANDLES) ||
         !stronghold_guest_write32(
             context->memory, args[0] + STARTUP_INFO_A_STD_INPUT_OFFSET,
             startup_handles[0]) ||
         !stronghold_guest_write32(
             context->memory, args[0] + STARTUP_INFO_A_STD_OUTPUT_OFFSET,
             startup_handles[1]) ||
         !stronghold_guest_write32(
             context->memory, args[0] + STARTUP_INFO_A_STD_ERROR_OFFSET,
             startup_handles[2]))) {
        raise_guest_access_violation(cpu);
        return;
    }

    (void)finish_stdcall(cpu, context, 4u);
}


void stronghold_win32_hle_get_command_line_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 0u))
        return;

    if (context->command_line_guest_va == 0u) {
        if (context->process_heap == NULL ||
            context->main_module_path[0] == '\0') {
            set_thread_last_error_value(context, cpu, 8u);
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
            return;
        }

        const size_t path_length = strlen(context->main_module_path);
        const size_t total = path_length + 4u; /* quotes + NUL */
        if (total > UINT32_MAX) {
            set_thread_last_error_value(context, cpu, 8u);
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
            return;
        }

        uint32_t guest_va = 0u;
        if (!stronghold_guest_heap_alloc(
                context->process_heap, (uint32_t)total, 4u, &guest_va)) {
            set_thread_last_error_value(context, cpu, 8u);
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
            return;
        }

        const size_t bounded_path = path_length;
        if (!stronghold_guest_write8(context->memory, guest_va, '"') ||
            !stronghold_guest_write_bytes(
                context->memory, guest_va + 1u,
                context->main_module_path, bounded_path) ||
            !stronghold_guest_write8(
                context->memory, guest_va + 1u + (uint32_t)bounded_path, '"') ||
            !stronghold_guest_write8(
                context->memory, guest_va + 2u + (uint32_t)bounded_path, 0u)) {
            (void)stronghold_guest_heap_free(
                context->process_heap, guest_va);
            raise_guest_access_violation(cpu);
            return;
        }

        lock_metadata(&guest_tls_metadata_lock, context);
        context->command_line_guest_va = guest_va;
        unlock_metadata(&guest_tls_metadata_lock);
    }

    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = context->command_line_guest_va;
}

void stronghold_win32_hle_get_system_directory_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;
    if (args[0] == 0u || args[1] == 0u) {
        set_thread_last_error_value(context, cpu, 87u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    const uint32_t written = write_guest_ascii_string(
        context, args[0], args[1], "C:\\Windows\\system32");
    if (written == 0u) {
        set_thread_last_error_value(context, cpu, 122u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = written;
}

void stronghold_win32_hle_get_system_info(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args) ||
        args[0] == 0u) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    uint8_t info[36] = {0};
    info[0] = 0u; /* PROCESSOR_ARCHITECTURE_INTEL */
    info[1] = 0u;
    info[4] = 0x00u; info[5] = 0x10u; info[6] = 0u; info[7] = 0u;
    info[8] = 0x00u; info[9] = 0x00u; info[10] = 0x01u; info[11] = 0u;
    info[12] = 0xFFu; info[13] = 0xFFu; info[14] = 0xFFu; info[15] = 0x03u;
    info[16] = 0x3Fu; info[17] = 0u; info[18] = 0u; info[19] = 0u;
    info[20] = 6u; info[21] = 0u; info[22] = 0u; info[23] = 0u;
    info[24] = 0x4Au; info[25] = 0x02u; info[26] = 0u; info[27] = 0u;
    info[28] = 0x00u; info[29] = 0x00u; info[30] = 0x01u; info[31] = 0u;
    info[32] = 6u; info[33] = 0u; info[34] = 0x12u; info[35] = 0x0Fu;
    if (!stronghold_guest_write_bytes(context->memory, args[0], info, sizeof(info))) {
        raise_guest_access_violation(cpu);
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_win32_hle_get_version(StrongholdX86CpuState *cpu)
{
    finish_noarg_u32(cpu, 0x23F00206u);
}

void stronghold_win32_hle_are_file_apis_ansi(StrongholdX86CpuState *cpu)
{
    finish_noarg_u32(cpu, 1u);
}

void stronghold_win32_hle_get_thread_locale(StrongholdX86CpuState *cpu)
{
    finish_noarg_u32(cpu, 0x0419u);
}

void stronghold_win32_hle_get_user_default_lang_id(StrongholdX86CpuState *cpu)
{
    finish_noarg_u32(cpu, 0x0019u);
}

void stronghold_win32_hle_get_system_default_lang_id(StrongholdX86CpuState *cpu)
{
    finish_noarg_u32(cpu, 0x0009u);
}

void stronghold_win32_hle_get_time_zone_information(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args) ||
        args[0] == 0u) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    uint8_t zero[172] = {0};
    if (!stronghold_guest_write_bytes(
            context->memory, args[0], zero, sizeof(zero))) {
        raise_guest_access_violation(cpu);
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u; /* TIME_ZONE_ID_UNKNOWN */
}

void stronghold_win32_hle_create_directory_a(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    char path[STRONGHOLD_WIN32_HLE_MAX_FILE_PATH];

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args) ||
        args[0] == 0u) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;

    /* Use the same game:/ root-confined path resolution as CreateFileA.
     * Relative DOS paths are anchored at the title CWD; traversal above the
     * mounted title root is rejected before the platform callback runs. */
    if (!read_guest_file_path(
            context, args[0], path, sizeof(path), cpu)) {
        if (cpu->exception_code == 0u)
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    if (context->create_directory == NULL) {
        set_thread_last_error_value(context, cpu, 50u); /* ERROR_NOT_SUPPORTED */
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    uint32_t error = 0u;
    const bool created = context->create_directory(
        context->create_directory_user, path, &error);
    set_thread_last_error_value(context, cpu, created ? 0u :
                                (error == 0u ? 31u : error));
    cpu->gpr[STRONGHOLD_X86_EAX] = created ? 1u : 0u;
}

void stronghold_win32_hle_find_first_file_a(StrongholdX86CpuState *cpu)
{
    enum { INVALID_HANDLE_VALUE = UINT32_MAX, ERROR_TOO_MANY_OPEN_FILES = 4u };
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    char path[STRONGHOLD_WIN32_HLE_MAX_FILE_PATH];
    StrongholdWin32HleFindData data = {0};
    uint32_t backend_handle = 0u;
    uint32_t error = 120u;
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;
    if (args[1] == 0u) {
        return_file_failure(context, cpu, 87u, INVALID_HANDLE_VALUE);
        return;
    }
    if (!read_guest_file_path(context, args[0], path, sizeof(path), cpu)) {
        cpu->gpr[STRONGHOLD_X86_EAX] = INVALID_HANDLE_VALUE;
        return;
    }
    if (context->find_first == NULL || context->find_next == NULL ||
        context->find_close == NULL) {
        return_file_failure(context, cpu, 120u, INVALID_HANDLE_VALUE);
        return;
    }
    if (!context->find_first(
            context->find_ops_user, path, &backend_handle, &data, &error)) {
        return_file_failure(context, cpu, error != 0u ? error : 2u,
                            INVALID_HANDLE_VALUE);
        return;
    }

    StrongholdWin32HleFindHandle *const find =
        allocate_find_handle(context);
    uint32_t guest_handle = 0u;
    if (find == NULL ||
        !allocate_guest_find_handle(context, &guest_handle)) {
        uint32_t close_error = 0u;
        (void)context->find_close(
            context->find_ops_user, backend_handle, &close_error);
        return_file_failure(context, cpu, ERROR_TOO_MANY_OPEN_FILES,
                            INVALID_HANDLE_VALUE);
        return;
    }
    if (!write_win32_find_data_a(context, args[1], &data)) {
        uint32_t close_error = 0u;
        (void)context->find_close(
            context->find_ops_user, backend_handle, &close_error);
        raise_guest_access_violation(cpu);
        return;
    }
    find->guest_handle = guest_handle;
    find->backend_handle = backend_handle;
    find->active = true;
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = guest_handle;
}

void stronghold_win32_hle_find_next_file_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    StrongholdWin32HleFindData data = {0};
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;
    if (args[1] == 0u) {
        return_file_failure(context, cpu, 87u, 0u);
        return;
    }
    StrongholdWin32HleFindHandle *const find =
        find_find_handle(context, args[0]);
    if (find == NULL || context->find_next == NULL) {
        return_file_failure(context, cpu, 6u, 0u);
        return;
    }
    uint32_t error = 0u;
    if (!context->find_next(
            context->find_ops_user, find->backend_handle, &data, &error)) {
        return_file_failure(context, cpu, error != 0u ? error : 18u, 0u);
        return;
    }
    if (!write_win32_find_data_a(context, args[1], &data)) {
        raise_guest_access_violation(cpu);
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_find_close(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    StrongholdWin32HleFindHandle *const find =
        find_find_handle(context, args[0]);
    if (find == NULL || context->find_close == NULL) {
        return_file_failure(context, cpu, 6u, 0u);
        return;
    }
    uint32_t error = 0u;
    const bool closed = context->find_close(
        context->find_ops_user, find->backend_handle, &error);
    if (closed) {
        /* Clear the synthetic handle only after the backend confirms closure. */
        memset(find, 0, sizeof(*find));
        set_thread_last_error_value(context, cpu, 0u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
    } else {
        /* Preserve the mapping after a backend error so the guest can retry. */
        return_file_failure(context, cpu, error != 0u ? error : 6u, 0u);
    }
}

void stronghold_win32_hle_get_file_attributes_a(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    char path[STRONGHOLD_WIN32_HLE_MAX_FILE_PATH];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args) ||
        args[0] == 0u ||
        !read_guest_ascii_string(context, args[0], path, sizeof(path))) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    const bool directory = context->path_exists != NULL &&
        context->path_exists(context->path_exists_user, path, true);
    const bool file = context->path_exists != NULL &&
        context->path_exists(context->path_exists_user, path, false);
    if (directory || file) {
        set_thread_last_error_value(context, cpu, 0u);
        cpu->gpr[STRONGHOLD_X86_EAX] =
            directory ? 0x10u : 0x20u; /* DIRECTORY / ARCHIVE */
        return;
    }

    set_thread_last_error_value(context, cpu, 2u);
    cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_MAX;
}

void stronghold_win32_hle_get_windows_directory_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;
    if (args[0] == 0u || args[1] == 0u) {
        set_thread_last_error_value(context, cpu, 87u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    const uint32_t written = write_guest_ascii_string(
        context, args[0], args[1], "C:\\Windows");
    if (written == 0u) {
        set_thread_last_error_value(context, cpu, 122u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = written;
}

void stronghold_win32_hle_get_console_mode(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;
    if (args[1] == 0u) {
        set_thread_last_error_value(context, cpu, 87u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    size_t index = 0u;
    if (!standard_handle_index(args[0], &index)) {
        set_thread_last_error_value(context, cpu, 87u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    uint32_t handle = 0u;
    bool configured = false;
    lock_metadata(&guest_tls_metadata_lock, context);
    configured = context->standard_handle_valid[index];
    if (configured)
        handle = context->standard_handles[index];
    unlock_metadata(&guest_tls_metadata_lock);

    if (!configured || handle == 0u || handle == UINT32_MAX ||
        find_file_handle(context, handle) != NULL) {
        set_thread_last_error_value(context, cpu, 6u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    /* A console is attached to each configured standard stream. Input uses
     * processed/line/echo/quick-edit defaults; output enables processed and
     * wrap-at-EOL handling. File handles are rejected above. */
    const uint32_t mode = index == 0u ? 0x00C7u : 0x0003u;
    if (!stronghold_guest_write32(context->memory, args[1], mode)) {
        raise_guest_access_violation(cpu);
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_get_console_cp(StrongholdX86CpuState *cpu)
{
    finish_noarg_u32(cpu, 437u);
}

void stronghold_win32_hle_get_console_output_cp(StrongholdX86CpuState *cpu)
{
    finish_noarg_u32(cpu, 437u);
}

void stronghold_win32_hle_set_handle_count(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = args[0];
}

void stronghold_win32_hle_global_alloc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;
    if (context->process_heap == NULL) {
        set_thread_last_error_value(context, cpu, 8u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    const uint32_t bytes = args[1] == 0u ? 1u : args[1];
    uint32_t guest_va = 0u;
    if (!stronghold_guest_heap_alloc(
            context->process_heap, bytes, 8u, &guest_va)) {
        set_thread_last_error_value(context, cpu, 8u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    if ((args[0] & 0x00000008u) != 0u) {
        for (uint32_t offset = 0u; offset < bytes; ++offset) {
            if (!stronghold_guest_write8(
                    context->memory, guest_va + offset, 0u)) {
                (void)stronghold_guest_heap_free(
                    context->process_heap, guest_va);
                raise_guest_access_violation(cpu);
                return;
            }
        }
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = guest_va;
}

void stronghold_win32_hle_global_free(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    if (args[0] == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    if (context->process_heap == NULL ||
        !stronghold_guest_heap_free(context->process_heap, args[0])) {
        set_thread_last_error_value(context, cpu, 6u);
        cpu->gpr[STRONGHOLD_X86_EAX] = args[0];
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_win32_hle_global_lock(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    if (args[0] == 0u) {
        set_thread_last_error_value(context, cpu, 6u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = args[0];
}

void stronghold_win32_hle_global_unlock(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

static bool build_guest_environment(
    StrongholdWin32HleContext *context)
{
    if (context == NULL || context->memory == NULL ||
        context->process_heap == NULL)
        return false;
    if (context->environment_guest_va != 0u)
        return true;

    static const char environment[] =
        "COMSPEC=C:\\Windows\\System32\\cmd.exe\0"
        "SYSTEMROOT=C:\\Windows\0"
        "WINDIR=C:\\Windows\0"
        "PATH=C:\\Windows\\System32;game:\\data\0"
        "TEMP=game:\\temp\0"
        "TMP=game:\\temp\0"
        "\0";
    enum { ENVIRONMENT_CAPACITY = 2048 };
    if (sizeof(environment) > ENVIRONMENT_CAPACITY)
        return false;

    char block[ENVIRONMENT_CAPACITY] = { 0 };
    memcpy(block, environment, sizeof(environment));
    uint32_t guest_va = 0u;
    if (!stronghold_guest_heap_alloc(
            context->process_heap, ENVIRONMENT_CAPACITY, 4u, &guest_va))
        return false;
    if (!stronghold_guest_write_bytes(
            context->memory, guest_va, block, sizeof(block))) {
        (void)stronghold_guest_heap_free(
            context->process_heap, guest_va);
        return false;
    }

    context->environment_guest_va = guest_va;
    context->environment_size = ENVIRONMENT_CAPACITY;
    return true;
}
void stronghold_win32_hle_get_environment_strings_a(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 0u))
        return;
    if (!build_guest_environment(context)) {
        set_thread_last_error_value(context, cpu, 8u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = context->environment_guest_va;
}

void stronghold_win32_hle_free_environment_strings_a(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    if (args[0] == 0u || args[0] == context->environment_guest_va) {
        set_thread_last_error_value(context, cpu, 0u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
        return;
    }

    set_thread_last_error_value(context, cpu, 6u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

static bool append_environment_entry(
    char *destination, size_t capacity, size_t *used,
    const char *entry, size_t entry_length)
{
    if (destination == NULL || used == NULL || entry == NULL ||
        *used > capacity || entry_length > capacity - *used ||
        capacity - *used - entry_length < 2u)
        return false;
    memcpy(destination + *used, entry, entry_length);
    *used += entry_length;
    destination[(*used)++] = '\0';
    return true;
}

void stronghold_win32_hle_set_environment_variable_a(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    char name[128];
    char value[512];
    const char *new_value = NULL;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args) ||
        args[0] == 0u ||
        !read_guest_ascii_string(context, args[0], name, sizeof(name))) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;
    if (name[0] == '\0' || strchr(name, '=') != NULL) {
        set_thread_last_error_value(context, cpu, 87u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    if (args[1] != 0u) {
        if (!read_guest_ascii_string(context, args[1], value, sizeof(value))) {
            set_thread_last_error_value(context, cpu, 87u);
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
            return;
        }
        new_value = value;
    }
    if (!build_guest_environment(context) ||
        context->environment_size < 4u ||
        context->environment_size > 2048u) {
        set_thread_last_error_value(context, cpu, 8u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    char old_block[2048];
    char new_block[2048] = { 0 };
    const size_t capacity = context->environment_size;
    if (!stronghold_guest_read_bytes(
            context->memory, context->environment_guest_va,
            old_block, capacity)) {
        raise_guest_access_violation(cpu);
        return;
    }

    bool found = false;
    size_t read_offset = 0u;
    size_t write_offset = 0u;
    while (read_offset < capacity && old_block[read_offset] != '\0') {
        size_t end = read_offset;
        while (end < capacity && old_block[end] != '\0')
            ++end;
        if (end == capacity) {
            raise_guest_access_violation(cpu);
            return;
        }
        const size_t entry_length = end - read_offset;
        const char *entry = old_block + read_offset;
        const char *equals = memchr(entry, '=', entry_length);
        if (equals == NULL || equals == entry) {
            raise_guest_access_violation(cpu);
            return;
        }
        const size_t key_length = (size_t)(equals - entry);
        char key[128];
        if (key_length == 0u || key_length >= sizeof(key)) {
            raise_guest_access_violation(cpu);
            return;
        }
        memcpy(key, entry, key_length);
        key[key_length] = '\0';

        if (ascii_case_equal(key, name)) {
            found = true;
            if (new_value != NULL) {
                char replacement[sizeof(name) + sizeof(value) + 1u];
                const size_t value_length = strlen(new_value);
                if (key_length + 1u + value_length >= sizeof(replacement)) {
                    set_thread_last_error_value(context, cpu, 87u);
                    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
                    return;
                }
                memcpy(replacement, key, key_length);
                replacement[key_length] = '=';
                memcpy(replacement + key_length + 1u, new_value, value_length);
                if (!append_environment_entry(
                        new_block, capacity, &write_offset,
                        replacement, key_length + 1u + value_length)) {
                    set_thread_last_error_value(context, cpu, 203u);
                    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
                    return;
                }
            }
        } else if (!append_environment_entry(
                       new_block, capacity, &write_offset,
                       entry, entry_length)) {
            set_thread_last_error_value(context, cpu, 203u);
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
            return;
        }
        read_offset = end + 1u;
    }
    if (!found && new_value != NULL) {
        char entry[sizeof(name) + sizeof(value) + 1u];
        const size_t key_length = strlen(name);
        const size_t value_length = strlen(new_value);
        memcpy(entry, name, key_length);
        entry[key_length] = '=';
        memcpy(entry + key_length + 1u, new_value, value_length);
        if (!append_environment_entry(
                new_block, capacity, &write_offset,
                entry, key_length + 1u + value_length)) {
            set_thread_last_error_value(context, cpu, 203u);
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
            return;
        }
    }

    if (!stronghold_guest_write_bytes(
            context->memory, context->environment_guest_va,
            new_block, capacity)) {
        raise_guest_access_violation(cpu);
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_global_handle(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    if (args[0] == 0u) {
        set_thread_last_error_value(context, cpu, 6u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = args[0];
}

void stronghold_win32_hle_sleep(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    if (context->delay_ms == NULL ||
        !context->delay_ms(context->delay_user, args[0])) {
        set_thread_last_error_value(context, cpu, 120u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_win32_hle_sleep_ex(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;
    if (args[1] != 0u || context->delay_ms == NULL ||
        !context->delay_ms(context->delay_user, args[0])) {
        set_thread_last_error_value(context, cpu,
            args[1] != 0u ? 50u : 120u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u; /* timeout completed; no APC delivered */
}

void stronghold_win32_hle_switch_to_thread(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 0u))
        return;
    if (context->yield == NULL) {
        set_thread_last_error_value(context, cpu, 120u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    context->yield(context->yield_user);
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_get_current_thread(StrongholdX86CpuState *cpu)
{
    finish_noarg_u32(cpu, UINT32_C(0xFFFFFFFE));
}

void stronghold_win32_hle_get_current_process(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 0u))
        return;
    /* Win32 GetCurrentProcess returns the pseudo-handle (HANDLE)-1. */
    cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_MAX;
}


static bool stronghold_utf8_next(
    const StrongholdWin32HleContext *context,uint32_t source,uint32_t length,
    uint32_t offset,uint32_t *cp,uint32_t *used,bool *invalid)
{
    uint8_t b0=0u;*invalid=false;*used=1u;
    if(offset>=length||!stronghold_guest_read8(context->memory,source+offset,&b0))return false;
    if(b0<0x80u){*cp=b0;return true;}
    uint32_t n,v,min;
    if(b0>=0xC2u&&b0<=0xDFu){n=2u;v=b0&0x1Fu;min=0x80u;}
    else if(b0>=0xE0u&&b0<=0xEFu){n=3u;v=b0&0x0Fu;min=0x800u;}
    else if(b0>=0xF0u&&b0<=0xF4u){n=4u;v=b0&7u;min=0x10000u;}
    else{*cp=0xFFFDu;*invalid=true;return true;}
    if(n>length-offset){*cp=0xFFFDu;*invalid=true;return true;}
    for(uint32_t i=1u;i<n;++i){uint8_t b=0u;
        if(!stronghold_guest_read8(context->memory,source+offset+i,&b))return false;
        if((b&0xC0u)!=0x80u){*cp=0xFFFDu;*invalid=true;return true;}
        v=(v<<6)|(b&0x3Fu);
    }
    if(v<min||v>0x10FFFFu||(v>=0xD800u&&v<=0xDFFFu)){
        *cp=0xFFFDu;*invalid=true;return true;
    }
    *cp=v;*used=n;return true;
}
static uint32_t stronghold_normalize_code_page(uint32_t code_page)
{
    if (code_page == 0u)
        return 1251u; /* CP_ACP */
    if (code_page == 1u)
        return 437u;  /* CP_OEMCP */
    return code_page;
}

static bool stronghold_code_page_supported(uint32_t code_page)
{
    code_page = stronghold_normalize_code_page(code_page);
    return code_page == 1251u || code_page == 437u || code_page == 65001u;
}

static bool stronghold_multibyte_next(
    const StrongholdWin32HleContext *context,uint32_t code_page,
    uint32_t source,uint32_t length,uint32_t offset,
    uint32_t *value,uint32_t *used,bool *invalid)
{
    static const uint16_t cp1251_high[128] = {
        0x0402u,0x0403u,0x201Au,0x0453u,0x201Eu,0x2026u,0x2020u,0x2021u,
        0x20ACu,0x2030u,0x0409u,0x2039u,0x040Au,0x040Cu,0x040Bu,0x040Fu,
        0x0452u,0x2018u,0x2019u,0x201Cu,0x201Du,0x2022u,0x2013u,0x2014u,
        0xFFFDu,0x2122u,0x0459u,0x203Au,0x045Au,0x045Cu,0x045Bu,0x045Fu,
        0x00A0u,0x040Eu,0x045Eu,0x0408u,0x00A4u,0x0490u,0x00A6u,0x00A7u,
        0x0401u,0x00A9u,0x0404u,0x00ABu,0x00ACu,0x00ADu,0x00AEu,0x0407u,
        0x00B0u,0x00B1u,0x0406u,0x0456u,0x0491u,0x00B5u,0x00B6u,0x00B7u,
        0x0451u,0x2116u,0x0454u,0x00BBu,0x0458u,0x0405u,0x0455u,0x0457u,
        0x0410u,0x0411u,0x0412u,0x0413u,0x0414u,0x0415u,0x0416u,0x0417u,
        0x0418u,0x0419u,0x041Au,0x041Bu,0x041Cu,0x041Du,0x041Eu,0x041Fu,
        0x0420u,0x0421u,0x0422u,0x0423u,0x0424u,0x0425u,0x0426u,0x0427u,
        0x0428u,0x0429u,0x042Au,0x042Bu,0x042Cu,0x042Du,0x042Eu,0x042Fu,
        0x0430u,0x0431u,0x0432u,0x0433u,0x0434u,0x0435u,0x0436u,0x0437u,
        0x0438u,0x0439u,0x043Au,0x043Bu,0x043Cu,0x043Du,0x043Eu,0x043Fu,
        0x0440u,0x0441u,0x0442u,0x0443u,0x0444u,0x0445u,0x0446u,0x0447u,
        0x0448u,0x0449u,0x044Au,0x044Bu,0x044Cu,0x044Du,0x044Eu,0x044Fu
    };
    static const uint16_t cp437_high[128] = {
        0x00C7u, 0x00FCu, 0x00E9u, 0x00E2u, 0x00E4u, 0x00E0u, 0x00E5u, 0x00E7u,
        0x00EAu, 0x00EBu, 0x00E8u, 0x00EFu, 0x00EEu, 0x00ECu, 0x00C4u, 0x00C5u,
        0x00C9u, 0x00E6u, 0x00C6u, 0x00F4u, 0x00F6u, 0x00F2u, 0x00FBu, 0x00F9u,
        0x00FFu, 0x00D6u, 0x00DCu, 0x00A2u, 0x00A3u, 0x00A5u, 0x20A7u, 0x0192u,
        0x00E1u, 0x00EDu, 0x00F3u, 0x00FAu, 0x00F1u, 0x00D1u, 0x00AAu, 0x00BAu,
        0x00BFu, 0x2310u, 0x00ACu, 0x00BDu, 0x00BCu, 0x00A1u, 0x00ABu, 0x00BBu,
        0x2591u, 0x2592u, 0x2593u, 0x2502u, 0x2524u, 0x2561u, 0x2562u, 0x2556u,
        0x2555u, 0x2563u, 0x2551u, 0x2557u, 0x255Du, 0x255Cu, 0x255Bu, 0x2510u,
        0x2514u, 0x2534u, 0x252Cu, 0x251Cu, 0x2500u, 0x253Cu, 0x255Eu, 0x255Fu,
        0x255Au, 0x2554u, 0x2569u, 0x2566u, 0x2560u, 0x2550u, 0x256Cu, 0x2567u,
        0x2568u, 0x2564u, 0x2565u, 0x2559u, 0x2558u, 0x2552u, 0x2553u, 0x256Bu,
        0x256Au, 0x2518u, 0x250Cu, 0x2588u, 0x2584u, 0x258Cu, 0x2590u, 0x2580u,
        0x03B1u, 0x00DFu, 0x0393u, 0x03C0u, 0x03A3u, 0x03C3u, 0x00B5u, 0x03C4u,
        0x03A6u, 0x0398u, 0x03A9u, 0x03B4u, 0x221Eu, 0x03C6u, 0x03B5u, 0x2229u,
        0x2261u, 0x00B1u, 0x2265u, 0x2264u, 0x2320u, 0x2321u, 0x00F7u, 0x2248u,
        0x00B0u, 0x2219u, 0x00B7u, 0x221Au, 0x207Fu, 0x00B2u, 0x25A0u, 0x00A0u,
    };
    code_page = stronghold_normalize_code_page(code_page);
    if(code_page==65001u)
        return stronghold_utf8_next(context,source,length,offset,value,used,invalid);
    if((code_page!=1251u&&code_page!=437u)||offset>=length)return false;
    uint8_t byte=0u;
    if(!stronghold_guest_read8(context->memory,source+offset,&byte))return false;
    if(byte<0x80u)
        *value=(uint32_t)byte;
    else if(code_page==437u)
        *value=(uint32_t)cp437_high[byte-0x80u];
    else
        *value=(uint32_t)cp1251_high[byte-0x80u];
    *used=1u;
    *invalid=(code_page==1251u&&byte==0x98u);
    return true;
}
static void stronghold_mbtowc_error(
    StrongholdX86CpuState *cpu,StrongholdWin32HleContext *context,uint32_t error)
{
    if(finish_stdcall(cpu,context,24u)){
        set_thread_last_error_value(context,cpu,error);
        cpu->gpr[STRONGHOLD_X86_EAX]=0u;
    }
}
void stronghold_win32_hle_multi_byte_to_wide_char(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context=get_context(cpu);
    uint32_t a[6],length=0u,required=0u;
    if(cpu==NULL)return;
    if(context==NULL||!read_stdcall_args(cpu,context,6u,a)){
        raise_guest_access_violation(cpu);return;
    }
    const uint32_t cp=stronghold_normalize_code_page(a[0]);
    const uint32_t flags=a[1],src=a[2],bytes=a[3],dst=a[4],capacity=a[5];
    if((cp!=65001u&&cp!=1251u&&cp!=437u)||src==0u||bytes==0u||capacity>INT32_MAX){
        stronghold_mbtowc_error(cpu,context,87u);return;
    }
    if(flags!=0u&&flags!=8u){stronghold_mbtowc_error(cpu,context,1004u);return;}
    if(bytes==UINT32_MAX){
        bool nul=false;
        for(length=0u;length<0x00100000u;++length){
            uint64_t va=(uint64_t)src+length;uint8_t ch=0u;
            if(va>UINT32_MAX||!stronghold_guest_read8(context->memory,(uint32_t)va,&ch)){
                raise_guest_access_violation(cpu);return;
            }
            if(ch==0u){++length;nul=true;break;}
        }
        if(!nul){stronghold_mbtowc_error(cpu,context,87u);return;}
    }else{
        if(bytes>INT32_MAX){stronghold_mbtowc_error(cpu,context,87u);return;}
        length=bytes;
        if(!stronghold_guest_memory_contains(context->memory,src,length)){
            raise_guest_access_violation(cpu);return;
        }
    }
    for(uint32_t off=0u;off<length;){
        uint32_t value=0u,used=0u;bool invalid=false;
        if(!stronghold_multibyte_next(context,cp,src,length,off,&value,&used,&invalid)){
            raise_guest_access_violation(cpu);return;
        }
        if(invalid&&(flags&8u)!=0u){stronghold_mbtowc_error(cpu,context,1113u);return;}
        required+=value>0xFFFFu?2u:1u;
        if(used==0u||used>length-off){raise_guest_access_violation(cpu);return;}
        off+=used;
    }
    if(capacity==0u){
        if(!finish_stdcall(cpu,context,24u))return;
        cpu->gpr[STRONGHOLD_X86_EAX]=required;return;
    }
    if(dst==0u){stronghold_mbtowc_error(cpu,context,87u);return;}
    if(capacity<required){stronghold_mbtowc_error(cpu,context,122u);return;}
    if(!stronghold_guest_memory_contains(context->memory,dst,(size_t)required*2u)){
        raise_guest_access_violation(cpu);return;
    }
    uint32_t out=0u;
    for(uint32_t off=0u;off<length;){
        uint32_t value=0u,used=0u;bool invalid=false;
        if(!stronghold_multibyte_next(context,cp,src,length,off,&value,&used,&invalid)){
            raise_guest_access_violation(cpu);return;
        }
        if(invalid)value=0xFFFDu;
        if(value<=0xFFFFu){
            if(!stronghold_guest_write16(context->memory,dst+out*2u,(uint16_t)value)){
                raise_guest_access_violation(cpu);return;
            }++out;
        }else{
            uint32_t x=value-0x10000u;
            uint16_t hi=(uint16_t)(0xD800u+(x>>10)),lo=(uint16_t)(0xDC00u+(x&0x3FFu));
            if(!stronghold_guest_write16(context->memory,dst+out*2u,hi)||
               !stronghold_guest_write16(context->memory,dst+(out+1u)*2u,lo)){
                raise_guest_access_violation(cpu);return;
            }out+=2u;
        }off+=used;
    }
    if(!finish_stdcall(cpu,context,24u))return;
    cpu->gpr[STRONGHOLD_X86_EAX]=required;
}


static void stronghold_wctomb_error(
    StrongholdX86CpuState *cpu,
    StrongholdWin32HleContext *context,
    uint32_t error)
{
    if (finish_stdcall(cpu, context, 32u)) {
        set_thread_last_error_value(context, cpu, error);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
    }
}

static bool stronghold_wide_next(
    const StrongholdWin32HleContext *context,
    uint32_t source,
    uint32_t length,
    uint32_t offset,
    uint32_t *value,
    uint32_t *used,
    bool *invalid)
{
    uint16_t first = 0u;
    const uint64_t address = (uint64_t)source + (uint64_t)offset * 2u;
    if (context == NULL || context->memory == NULL ||
        value == NULL || used == NULL || invalid == NULL ||
        offset >= length || address > UINT32_MAX - 1u ||
        !stronghold_guest_read16(context->memory, (uint32_t)address, &first))
        return false;

    *used = 1u;
    *invalid = false;
    if (first >= 0xD800u && first <= 0xDBFFu) {
        uint16_t second = 0u;
        if (offset + 1u < length && address <= UINT32_MAX - 3u &&
            stronghold_guest_read16(
                context->memory, (uint32_t)(address + 2u), &second) &&
            second >= 0xDC00u && second <= 0xDFFFu) {
            *value = 0x10000u +
                (((uint32_t)first - 0xD800u) << 10) +
                ((uint32_t)second - 0xDC00u);
            *used = 2u;
            return true;
        }
        *value = 0xFFFDu;
        *invalid = true;
        return true;
    }
    if (first >= 0xDC00u && first <= 0xDFFFu) {
        *value = 0xFFFDu;
        *invalid = true;
        return true;
    }
    *value = (uint32_t)first;
    return true;
}

static bool stronghold_single_byte_encode(
    uint32_t code_page, uint32_t value, uint8_t *byte)
{
    static const uint16_t cp1251_high[128] = {
        0x0402u,0x0403u,0x201Au,0x0453u,0x201Eu,0x2026u,0x2020u,0x2021u,
        0x20ACu,0x2030u,0x0409u,0x2039u,0x040Au,0x040Cu,0x040Bu,0x040Fu,
        0x0452u,0x2018u,0x2019u,0x201Cu,0x201Du,0x2022u,0x2013u,0x2014u,
        0xFFFDu,0x2122u,0x0459u,0x203Au,0x045Au,0x045Cu,0x045Bu,0x045Fu,
        0x00A0u,0x040Eu,0x045Eu,0x0408u,0x00A4u,0x0490u,0x00A6u,0x00A7u,
        0x0401u,0x00A9u,0x0404u,0x00ABu,0x00ACu,0x00ADu,0x00AEu,0x0407u,
        0x00B0u,0x00B1u,0x0406u,0x0456u,0x0491u,0x00B5u,0x00B6u,0x00B7u,
        0x0451u,0x2116u,0x0454u,0x00BBu,0x0458u,0x0405u,0x0455u,0x0457u,
        0x0410u,0x0411u,0x0412u,0x0413u,0x0414u,0x0415u,0x0416u,0x0417u,
        0x0418u,0x0419u,0x041Au,0x041Bu,0x041Cu,0x041Du,0x041Eu,0x041Fu,
        0x0420u,0x0421u,0x0422u,0x0423u,0x0424u,0x0425u,0x0426u,0x0427u,
        0x0428u,0x0429u,0x042Au,0x042Bu,0x042Cu,0x042Du,0x042Eu,0x042Fu,
        0x0430u,0x0431u,0x0432u,0x0433u,0x0434u,0x0435u,0x0436u,0x0437u,
        0x0438u,0x0439u,0x043Au,0x043Bu,0x043Cu,0x043Du,0x043Eu,0x043Fu,
        0x0440u,0x0441u,0x0442u,0x0443u,0x0444u,0x0445u,0x0446u,0x0447u,
        0x0448u,0x0449u,0x044Au,0x044Bu,0x044Cu,0x044Du,0x044Eu,0x044Fu
    };
    static const uint16_t cp437_high[128] = {
        0x00C7u,0x00FCu,0x00E9u,0x00E2u,0x00E4u,0x00E0u,0x00E5u,0x00E7u,
        0x00EAu,0x00EBu,0x00E8u,0x00EFu,0x00EEu,0x00ECu,0x00C4u,0x00C5u,
        0x00C9u,0x00E6u,0x00C6u,0x00F4u,0x00F6u,0x00F2u,0x00FBu,0x00F9u,
        0x00FFu,0x00D6u,0x00DCu,0x00A2u,0x00A3u,0x00A5u,0x20A7u,0x0192u,
        0x00E1u,0x00EDu,0x00F3u,0x00FAu,0x00F1u,0x00D1u,0x00AAu,0x00BAu,
        0x00BFu,0x2310u,0x00ACu,0x00BDu,0x00BCu,0x00A1u,0x00ABu,0x00BBu,
        0x2591u,0x2592u,0x2593u,0x2502u,0x2524u,0x2561u,0x2562u,0x2556u,
        0x2555u,0x2563u,0x2551u,0x2557u,0x255Du,0x255Cu,0x255Bu,0x2510u,
        0x2514u,0x2534u,0x252Cu,0x251Cu,0x2500u,0x253Cu,0x255Eu,0x255Fu,
        0x255Au,0x2554u,0x2569u,0x2566u,0x2560u,0x2550u,0x256Cu,0x2567u,
        0x2568u,0x2564u,0x2565u,0x2559u,0x2558u,0x2552u,0x2553u,0x256Bu,
        0x256Au,0x2518u,0x250Cu,0x2588u,0x2584u,0x258Cu,0x2590u,0x2580u,
        0x03B1u,0x00DFu,0x0393u,0x03C0u,0x03A3u,0x03C3u,0x00B5u,0x03C4u,
        0x03A6u,0x0398u,0x03A9u,0x03B4u,0x221Eu,0x03C6u,0x03B5u,0x2229u,
        0x2261u,0x00B1u,0x2265u,0x2264u,0x2320u,0x2321u,0x00F7u,0x2248u,
        0x00B0u,0x2219u,0x00B7u,0x221Au,0x207Fu,0x00B2u,0x25A0u,0x00A0u
    };

    if (byte == NULL)
        return false;
    if (value < 0x80u) {
        *byte = (uint8_t)value;
        return true;
    }
    const uint16_t *table = code_page == 1251u ? cp1251_high :
        (code_page == 437u ? cp437_high : NULL);
    if (table == NULL)
        return false;
    for (uint32_t i = 0u; i < 128u; ++i) {
        if (table[i] == value && value != 0xFFFDu) {
            *byte = (uint8_t)(i + 0x80u);
            return true;
        }
    }
    return false;
}


static bool read_guest_file_path_w(
    StrongholdWin32HleContext *context,
    uint32_t guest_address,
    char *destination,
    size_t capacity,
    StrongholdX86CpuState *cpu)
{
    char source[STRONGHOLD_WIN32_HLE_MAX_FILE_PATH];
    if (context == NULL || context->memory == NULL ||
        destination == NULL || capacity == 0u)
        return false;

    for (size_t i = 0u; i < sizeof(source); ++i) {
        const uint64_t address =
            (uint64_t)guest_address + (uint64_t)i * sizeof(uint16_t);
        uint16_t value = 0u;
        uint8_t encoded = 0u;
        if (address > UINT32_MAX - 1u ||
            !stronghold_guest_read16(
                context->memory, (uint32_t)address, &value)) {
            raise_guest_access_violation(cpu);
            return false;
        }
        if (value == 0u) {
            source[i] = '\0';
            if (!normalize_guest_file_path(
                    context, source, destination, capacity)) {
                set_thread_last_error_value(context, cpu, 5u);
                return false;
            }
            return true;
        }
        if (value < 0x20u) {
            set_thread_last_error_value(context, cpu, 87u);
            return false;
        }
        if (!stronghold_single_byte_encode(1251u, value, &encoded)) {
            set_thread_last_error_value(context, cpu, 1113u);
            return false;
        }
        source[i] = (char)encoded;
    }

    set_thread_last_error_value(context, cpu, 206u);
    return false;
}

/* CreateFileW intentionally targets the title's CP1251 VFS namespace.
 * Paths remain sandboxed by normalize_guest_file_path and injected callbacks. */
void stronghold_win32_hle_create_file_w(StrongholdX86CpuState *cpu)
{
    enum { GENERIC_WRITE_ACCESS = 0x40000000u, INVALID_HANDLE = UINT32_MAX };
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[7];
    char path[STRONGHOLD_WIN32_HLE_MAX_FILE_PATH];
    uint32_t backend_handle = 0u;
    uint32_t error = 120u;
    uint64_t size = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 7u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 28u))
        return;
    if (!read_guest_file_path_w(
            context, args[0], path, sizeof(path), cpu)) {
        if (cpu->exception_code == 0u)
            cpu->gpr[STRONGHOLD_X86_EAX] = INVALID_HANDLE;
        return;
    }

    if (args[3] != 0u || args[6] != 0u ||
        args[4] < 1u || args[4] > 5u) {
        return_file_failure(context, cpu, 87u, INVALID_HANDLE);
        return;
    }
    if (context->open_file == NULL || context->close_file == NULL ||
        !context->open_file(
            context->file_ops_user, path, args[1], args[2],
            args[4], args[5], &backend_handle, &size, &error) ||
        backend_handle == 0u) {
        return_file_failure(context, cpu, error, INVALID_HANDLE);
        return;
    }

    StrongholdWin32HleFileHandle *const slot =
        allocate_file_handle(context);
    if (slot == NULL) {
        uint32_t close_error = 0u;
        if (context->close_file != NULL)
            (void)context->close_file(
                context->file_ops_user, backend_handle, &close_error);
        return_file_failure(context, cpu, 8u, INVALID_HANDLE);
        return;
    }

    const size_t slot_index = (size_t)(slot - context->file_handles);
    const uint32_t guest_handle =
        UINT32_C(0xE1000000) + (uint32_t)(slot_index * 4u);
    *slot = (StrongholdWin32HleFileHandle){
        .guest_handle = guest_handle,
        .backend_handle = backend_handle,
        .size = size,
        .position = 0u,
        .writable = (args[1] & GENERIC_WRITE_ACCESS) != 0u,
        .active = true
    };
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = guest_handle;
}

/* The production console sink accepts the title's CP1251 byte stream.
 * One accepted WCHAR maps to one CP1251 byte, so partial-write counts remain
 * counts of UTF-16 code units. Unrepresentable values fail explicitly. */
void stronghold_win32_hle_write_console_w(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[5];
    uint8_t *temporary = NULL;
    size_t characters_written = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 5u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 20u))
        return;
    if (args[3] == 0u || args[4] != 0u ||
        args[2] > STRONGHOLD_WIN32_HLE_MAX_FILE_TRANSFER /
            sizeof(uint16_t) ||
        (args[2] != 0u && args[1] == 0u)) {
        return_file_failure(context, cpu, 87u, 0u);
        return;
    }

    bool is_output_handle = false;
    lock_metadata(&guest_tls_metadata_lock, context);
    for (size_t i = 1u;
         i < STRONGHOLD_WIN32_HLE_STANDARD_HANDLE_COUNT; ++i) {
        if (context->standard_handle_valid[i] &&
            context->standard_handles[i] == args[0]) {
            is_output_handle = true;
            break;
        }
    }
    unlock_metadata(&guest_tls_metadata_lock);
    if (!is_output_handle || find_file_handle(context, args[0]) != NULL) {
        return_file_failure(context, cpu, 6u, 0u);
        return;
    }
    if (!stronghold_guest_write32(context->memory, args[3], 0u)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (args[2] == 0u) {
        set_thread_last_error_value(context, cpu, 0u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
        return;
    }
    if (context->write_console == NULL) {
        return_file_failure(context, cpu, 120u, 0u);
        return;
    }

    const size_t input_bytes = (size_t)args[2] * sizeof(uint16_t);
    if (!stronghold_guest_memory_contains(
            context->memory, args[1], input_bytes)) {
        raise_guest_access_violation(cpu);
        return;
    }
    temporary = (uint8_t *)malloc((size_t)args[2]);
    if (temporary == NULL) {
        return_file_failure(context, cpu, 8u, 0u);
        return;
    }

    for (uint32_t i = 0u; i < args[2]; ++i) {
        uint16_t value = 0u;
        const uint64_t source_address =
            (uint64_t)args[1] + (uint64_t)i * sizeof(uint16_t);
        if (source_address > UINT32_MAX - 1u ||
            !stronghold_guest_read16(
                context->memory, (uint32_t)source_address, &value)) {
            free(temporary);
            raise_guest_access_violation(cpu);
            return;
        }
        if (!stronghold_single_byte_encode(1251u, value, &temporary[i])) {
            free(temporary);
            return_file_failure(context, cpu, 1113u, 0u);
            return;
        }
    }

    uint32_t error = 31u;
    const bool success = context->write_console(
        context->write_console_user, args[0], temporary,
        (size_t)args[2], &characters_written, &error);
    free(temporary);
    if (!success) {
        return_file_failure(context, cpu, error, 0u);
        return;
    }
    if (characters_written > (size_t)args[2]) {
        return_file_failure(context, cpu, 13u, 0u);
        return;
    }
    if (characters_written > UINT32_MAX ||
        !stronghold_guest_write32(
            context->memory, args[3], (uint32_t)characters_written)) {
        raise_guest_access_violation(cpu);
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

static bool stronghold_wide_to_multibyte_next(
    const StrongholdWin32HleContext *context,
    uint32_t code_page,
    uint32_t source,
    uint32_t length,
    uint32_t offset,
    uint8_t default_char,
    uint8_t output[4],
    uint32_t *input_used,
    uint32_t *output_used,
    bool *invalid,
    bool *used_default)
{
    uint32_t value = 0u, used = 0u;
    bool bad = false;
    if (output == NULL || input_used == NULL || output_used == NULL ||
        invalid == NULL || used_default == NULL ||
        !stronghold_wide_next(
            context, source, length, offset, &value, &used, &bad))
        return false;
    *input_used = used;
    *invalid = bad;
    *output_used = 0u;

    if (code_page == 65001u) {
        if (bad)
            value = 0xFFFDu;
        if (value <= 0x7Fu) {
            output[0] = (uint8_t)value;
            *output_used = 1u;
        } else if (value <= 0x7FFu) {
            output[0] = (uint8_t)(0xC0u | (value >> 6));
            output[1] = (uint8_t)(0x80u | (value & 0x3Fu));
            *output_used = 2u;
        } else if (value <= 0xFFFFu) {
            output[0] = (uint8_t)(0xE0u | (value >> 12));
            output[1] = (uint8_t)(0x80u | ((value >> 6) & 0x3Fu));
            output[2] = (uint8_t)(0x80u | (value & 0x3Fu));
            *output_used = 3u;
        } else {
            output[0] = (uint8_t)(0xF0u | (value >> 18));
            output[1] = (uint8_t)(0x80u | ((value >> 12) & 0x3Fu));
            output[2] = (uint8_t)(0x80u | ((value >> 6) & 0x3Fu));
            output[3] = (uint8_t)(0x80u | (value & 0x3Fu));
            *output_used = 4u;
        }
        return true;
    }

    uint8_t encoded = 0u;
    if (!bad && stronghold_single_byte_encode(code_page, value, &encoded))
        output[0] = encoded;
    else {
        output[0] = default_char;
        *used_default = true;
    }
    *output_used = 1u;
    return true;
}

void stronghold_win32_hle_wide_char_to_multi_byte(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[8];
    uint32_t length = 0u;
    uint64_t required = 0u;
    uint8_t default_char = (uint8_t)'?';
    bool used_default = false;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 8u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }

    const uint32_t code_page = stronghold_normalize_code_page(args[0]);
    const uint32_t flags = args[1];
    const uint32_t source = args[2];
    const uint32_t source_count = args[3];
    const uint32_t destination = args[4];
    const uint32_t destination_capacity = args[5];
    const uint32_t default_char_va = args[6];
    const uint32_t used_default_va = args[7];

    if (!stronghold_code_page_supported(code_page) ||
        source == 0u || source_count == 0u ||
        (source_count != UINT32_MAX && source_count > INT32_MAX) ||
        destination_capacity > INT32_MAX) {
        stronghold_wctomb_error(cpu, context, 87u);
        return;
    }

    if (code_page == 65001u) {
        if ((flags != 0u && flags != 0x80u) ||
            default_char_va != 0u || used_default_va != 0u) {
            stronghold_wctomb_error(
                cpu, context, (flags != 0u && flags != 0x80u) ? 1004u : 87u);
            return;
        }
    } else if (flags != 0u && flags != 0x400u) {
        stronghold_wctomb_error(cpu, context, 1004u);
        return;
    }

    if (default_char_va != 0u &&
        !stronghold_guest_read8(
            context->memory, default_char_va, &default_char)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (used_default_va != 0u &&
        !stronghold_guest_memory_contains(
            context->memory, used_default_va, sizeof(uint32_t))) {
        raise_guest_access_violation(cpu);
        return;
    }

    if (source_count == UINT32_MAX) {
        bool terminated = false;
        for (length = 0u; length < 0x00080000u; ++length) {
            const uint64_t address =
                (uint64_t)source + (uint64_t)length * 2u;
            uint16_t character = 0u;
            if (address > UINT32_MAX - 1u ||
                !stronghold_guest_read16(
                    context->memory, (uint32_t)address, &character)) {
                raise_guest_access_violation(cpu);
                return;
            }
            if (character == 0u) {
                ++length;
                terminated = true;
                break;
            }
        }
        if (!terminated) {
            stronghold_wctomb_error(cpu, context, 87u);
            return;
        }
    } else {
        length = source_count;
    }

    const size_t source_bytes = (size_t)length * 2u;
    if (!stronghold_guest_memory_contains(
            context->memory, source, source_bytes)) {
        raise_guest_access_violation(cpu);
        return;
    }

    for (uint32_t offset = 0u; offset < length;) {
        uint8_t encoded[4] = {0u, 0u, 0u, 0u};
        uint32_t input_used = 0u, output_used = 0u;
        bool invalid = false;
        if (!stronghold_wide_to_multibyte_next(
                context, code_page, source, length, offset, default_char,
                encoded, &input_used, &output_used, &invalid,
                &used_default)) {
            raise_guest_access_violation(cpu);
            return;
        }
        if (code_page == 65001u && invalid && (flags & 0x80u) != 0u) {
            stronghold_wctomb_error(cpu, context, 1113u);
            return;
        }
        if (input_used == 0u || input_used > length - offset ||
            output_used == 0u ||
            required > (uint64_t)INT32_MAX - output_used) {
            stronghold_wctomb_error(cpu, context, 87u);
            return;
        }
        required += output_used;
        offset += input_used;
    }

    if (destination_capacity == 0u) {
        if (!finish_stdcall(cpu, context, 32u))
            return;
        if (used_default_va != 0u &&
            !stronghold_guest_write32(
                context->memory, used_default_va, used_default ? 1u : 0u)) {
            raise_guest_access_violation(cpu);
            return;
        }
        cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)required;
        return;
    }

    if (destination == 0u) {
        stronghold_wctomb_error(cpu, context, 87u);
        return;
    }
    if (destination_capacity < required) {
        stronghold_wctomb_error(cpu, context, 122u);
        return;
    }
    if ((uint64_t)destination + required > UINT64_C(0x100000000) ||
        !stronghold_guest_memory_contains(
            context->memory, destination, (size_t)required)) {
        raise_guest_access_violation(cpu);
        return;
    }
    const uint64_t source_end = (uint64_t)source + source_bytes;
    const uint64_t destination_end = (uint64_t)destination + required;
    if ((uint64_t)destination < source_end &&
        (uint64_t)source < destination_end) {
        stronghold_wctomb_error(cpu, context, 87u);
        return;
    }

    if (!finish_stdcall(cpu, context, 32u))
        return;

    used_default = false;
    uint32_t output_offset = 0u;
    for (uint32_t offset = 0u; offset < length;) {
        uint8_t encoded[4] = {0u, 0u, 0u, 0u};
        uint32_t input_used = 0u, output_used = 0u;
        bool invalid = false;
        if (!stronghold_wide_to_multibyte_next(
                context, code_page, source, length, offset, default_char,
                encoded, &input_used, &output_used, &invalid,
                &used_default) ||
            (code_page == 65001u && invalid && (flags & 0x80u) != 0u) ||
            !stronghold_guest_write_bytes(
                context->memory, destination + output_offset,
                encoded, (size_t)output_used)) {
            raise_guest_access_violation(cpu);
            return;
        }
        output_offset += output_used;
        offset += input_used;
    }

    if (used_default_va != 0u &&
        !stronghold_guest_write32(
            context->memory, used_default_va, used_default ? 1u : 0u)) {
        raise_guest_access_violation(cpu);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = output_offset;
}


static bool build_guest_environment_w(
    StrongholdWin32HleContext *context)
{
    uint32_t byte_count = 0u;
    uint32_t wide_units = 0u;
    uint8_t previous = 1u;
    bool terminated = false;
    uint32_t guest_va = 0u;
    uint64_t wide_bytes = 0u;

    if (context == NULL || context->memory == NULL ||
        context->process_heap == NULL)
        return false;
    if (context->environment_w_guest_va != 0u)
        return true;
    if (!build_guest_environment(context) ||
        context->environment_size < 2u ||
        context->environment_size > 2048u)
        return false;

    /* The ANSI environment is a CP1251 MULTI_SZ. Include both trailing NULs. */
    for (byte_count = 0u;
         byte_count < context->environment_size;
         ++byte_count) {
        uint8_t current = 0u;
        if (!stronghold_guest_read8(
                context->memory,
                context->environment_guest_va + byte_count,
                &current))
            return false;
        ++wide_units;
        if (current == 0u && previous == 0u) {
            terminated = true;
            ++byte_count;
            break;
        }
        previous = current;
    }
    if (!terminated || wide_units < 2u)
        return false;

    wide_bytes = (uint64_t)wide_units * sizeof(uint16_t);
    if (wide_bytes > UINT32_MAX)
        return false;
    if (!stronghold_guest_heap_alloc(
            context->process_heap, (uint32_t)wide_bytes, 4u, &guest_va))
        return false;

    uint32_t output_units = 0u;
    for (uint32_t offset = 0u; offset < byte_count;) {
        uint32_t value = 0u;
        uint32_t used = 0u;
        bool invalid = false;
        if (!stronghold_multibyte_next(
                context, 1251u, context->environment_guest_va,
                byte_count, offset, &value, &used, &invalid) ||
            used == 0u || used > byte_count - offset ||
            output_units >= wide_units ||
            !stronghold_guest_write16(
                context->memory,
                guest_va + output_units * 2u,
                (uint16_t)(invalid ? 0xFFFDu : value))) {
            (void)stronghold_guest_heap_free(
                context->process_heap, guest_va);
            return false;
        }
        ++output_units;
        offset += used;
    }
    if (output_units != wide_units) {
        (void)stronghold_guest_heap_free(context->process_heap, guest_va);
        return false;
    }

    context->environment_w_guest_va = guest_va;
    context->environment_w_size = (uint32_t)wide_bytes;
    context->environment_w_refcount = 0u;
    return true;
}

void stronghold_win32_hle_get_environment_strings_w(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);

    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 0u))
        return;
    if (!build_guest_environment_w(context) ||
        context->environment_w_refcount == UINT32_MAX) {
        set_thread_last_error_value(context, cpu, 8u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    ++context->environment_w_refcount;
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = context->environment_w_guest_va;
}

void stronghold_win32_hle_free_environment_strings_w(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    if (args[0] == 0u ||
        args[0] != context->environment_w_guest_va ||
        context->environment_w_refcount == 0u ||
        context->process_heap == NULL) {
        set_thread_last_error_value(context, cpu, 6u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    --context->environment_w_refcount;
    if (context->environment_w_refcount == 0u) {
        if (!stronghold_guest_heap_free(
                context->process_heap, context->environment_w_guest_va)) {
            ++context->environment_w_refcount;
            set_thread_last_error_value(context, cpu, 6u);
            cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
            return;
        }
        context->environment_w_guest_va = 0u;
        context->environment_w_size = 0u;
    }

    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_get_proc_address(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    StrongholdWin32HleProcAddressDiagnostics *const diagnostics =
        context != NULL ? &context->proc_address_diagnostics : NULL;
    uint32_t args[2];
    char requested[STRONGHOLD_PE32_SYMBOL_NAME_BYTES];
    const StrongholdPe32Image *module = NULL;
    StrongholdPe32ExportResult lookup = STRONGHOLD_PE32_EXPORT_INVALID;
    uint32_t function_va = 0u;
    bool by_ordinal = false;

    if (cpu == NULL)
        return;
    if (diagnostics != NULL) {
        ++diagnostics->calls;
        diagnostics->entry_esp = cpu->gpr[STRONGHOLD_X86_ESP];
        diagnostics->return_address = 0u;
        diagnostics->raw_module_argument = 0u;
        diagnostics->raw_symbol_argument = 0u;
        diagnostics->failure_stage = 1u; /* argument frame not decoded */
        diagnostics->module_handle = 0u;
        diagnostics->by_ordinal = 0u;
        diagnostics->ordinal = 0u;
        diagnostics->result = 0u;
        diagnostics->symbol[0] = '\0';
        (void)stronghold_guest_read32(
            context->memory, diagnostics->entry_esp,
            &diagnostics->return_address);
    }
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (diagnostics != NULL) {
        diagnostics->module_handle = args[0];
        diagnostics->raw_module_argument = args[0];
        diagnostics->raw_symbol_argument = args[1];
        diagnostics->failure_stage = 2u; /* raw arguments decoded */
    }

    /* MAKEINTRESOURCE-style ordinals have a zero high word. Names are
     * case-sensitive export strings and must be readable in guest memory. */
    by_ordinal = (args[1] & UINT32_C(0xFFFF0000)) == 0u;
    if (!by_ordinal &&
        !read_guest_ascii_string(
            context, args[1], requested, sizeof(requested))) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (diagnostics != NULL) {
        diagnostics->by_ordinal = by_ordinal ? 1u : 0u;
        diagnostics->ordinal = by_ordinal ? (args[1] & 0xFFFFu) : 0u;
        if (!by_ordinal) {
            const size_t symbol_capacity = sizeof(diagnostics->symbol);
            const size_t symbol_length = strlen(requested);
            const size_t symbol_copy = symbol_length < symbol_capacity - 1u
                ? symbol_length : symbol_capacity - 1u;
            memcpy(diagnostics->symbol, requested, symbol_copy);
            diagnostics->symbol[symbol_copy] = '\0';
        }
        diagnostics->failure_stage = 3u; /* symbol argument validated */
    }
    if (!finish_stdcall(cpu, context, 8u)) {
        if (diagnostics != NULL)
            diagnostics->failure_stage = 4u; /* stdcall return failed */
        return;
    }
    if (diagnostics != NULL)
        diagnostics->failure_stage = 0u;

    if (context->module_registry != NULL)
        module = stronghold_guest_module_find_by_base(
            context->module_registry, args[0]);
    if (module == NULL) {
        if (diagnostics != NULL)
            diagnostics->failure_stage = 5u; /* unknown module handle */
        set_thread_last_error_value(context, cpu, 6u); /* ERROR_INVALID_HANDLE */
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    lookup = by_ordinal
        ? stronghold_pe32_find_export_by_ordinal(
            context->memory, module, args[1] & 0xFFFFu, &function_va)
        : stronghold_pe32_find_export_by_name(
            context->memory, module, requested, &function_va);
    if (diagnostics != NULL) {
        diagnostics->result =
            lookup == STRONGHOLD_PE32_EXPORT_FOUND ? function_va : 0u;
        if (lookup != STRONGHOLD_PE32_EXPORT_FOUND)
            diagnostics->failure_stage = 6u; /* export lookup did not resolve */
    }
    if (!by_ordinal && strcmp(requested, "FlsAlloc") == 0) {
        ++context->proc_address_diagnostics.fls_alloc_lookup_calls;
        if (lookup == STRONGHOLD_PE32_EXPORT_FOUND)
            ++context->proc_address_diagnostics.fls_alloc_lookup_found;
        context->proc_address_diagnostics.fls_alloc_lookup_result =
            lookup == STRONGHOLD_PE32_EXPORT_FOUND ? function_va : 0u;
    }
    if (!by_ordinal &&
        strcmp(requested, "InitializeCriticalSectionAndSpinCount") == 0) {
        ++context->proc_address_diagnostics
            .initialize_critical_section_and_spin_count_calls;
        if (lookup == STRONGHOLD_PE32_EXPORT_FOUND)
            ++context->proc_address_diagnostics
                .initialize_critical_section_and_spin_count_found;
    }
    if (lookup == STRONGHOLD_PE32_EXPORT_FOUND) {
        cpu->gpr[STRONGHOLD_X86_EAX] = function_va;
        return;
    }

    if (lookup == STRONGHOLD_PE32_EXPORT_INVALID)
        set_thread_last_error_value(context, cpu, 87u); /* ERROR_INVALID_PARAMETER */
    else
        set_thread_last_error_value(context, cpu, 127u); /* ERROR_PROC_NOT_FOUND */
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

/* The synthetic NTDLL image is resident for process lifetime. This implements
 * the LdrUnloadDll NTSTATUS/stdcall contract and consumes only dynamic refs. */
void stronghold_win32_hle_ldr_unload_dll(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    const int module_index = builtin_module_index_from_handle(context, args[0]);
    if (module_index < 0) {
        cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_C(0xC0000135); /* STATUS_DLL_NOT_FOUND */
        return;
    }
    lock_metadata(&guest_tls_metadata_lock, context);
    uint32_t *const references =
        &context->builtin_module_refcounts[(size_t)module_index];
    if (*references > 1u)
        --*references;
    unlock_metadata(&guest_tls_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u; /* STATUS_SUCCESS */
}

void stronghold_win32_hle_get_module_handle_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    char requested[260];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (args[0] != 0u &&
        !read_guest_ascii_string(context, args[0], requested,
                                 sizeof(requested))) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    uint32_t result = 0u;
    const int builtin_index = args[0] != 0u
        ? builtin_module_index_from_name(requested) : -1;
    lock_metadata(&guest_tls_metadata_lock, context);
    if (builtin_index >= 0) {
        result = context->module_registry != NULL
            ? context->builtin_module_guest_bases[(size_t)builtin_index]
            : builtin_modules[(size_t)builtin_index].handle;
    } else if (context->main_module_base != 0u &&
               (args[0] == 0u ||
                ascii_case_equal(path_basename(requested),
                                 context->main_module_name))) {
        result = context->main_module_base;
    }
    unlock_metadata(&guest_tls_metadata_lock);

    if (result == 0u) {
        lock_metadata(&guest_tls_metadata_lock, context);
        *thread_last_error(context, cpu, true) = 126u; /* ERROR_MOD_NOT_FOUND */
        unlock_metadata(&guest_tls_metadata_lock);
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

void stronghold_win32_hle_load_library_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    char requested[STRONGHOLD_WIN32_HLE_MAX_MODULE_PATH];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!read_guest_ascii_string(context, args[0], requested, sizeof(requested))) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    const int module_index = builtin_module_index_from_name(requested);
    if (module_index < 0) {
        set_thread_last_error_value(context, cpu, 126u); /* ERROR_MOD_NOT_FOUND */
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    const uint32_t module_handle = context->module_registry != NULL
        ? context->builtin_module_guest_bases[(size_t)module_index]
        : builtin_modules[(size_t)module_index].handle;
    if (module_handle == 0u) {
        set_thread_last_error_value(context, cpu, 126u); /* ERROR_MOD_NOT_FOUND */
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    lock_metadata(&guest_tls_metadata_lock, context);
    uint32_t *const references = &context->builtin_module_refcounts[(size_t)module_index];
    if (*references == UINT32_MAX) {
        unlock_metadata(&guest_tls_metadata_lock);
        set_thread_last_error_value(context, cpu, 8u); /* ERROR_NOT_ENOUGH_MEMORY */
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    ++*references;
    unlock_metadata(&guest_tls_metadata_lock);

    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = module_handle;
}

void stronghold_win32_hle_free_library(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    const int module_index = builtin_module_index_from_handle(context, args[0]);
    if (module_index < 0) {
        set_thread_last_error_value(context, cpu, 6u); /* ERROR_INVALID_HANDLE */
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    lock_metadata(&guest_tls_metadata_lock, context);
    uint32_t *const references = &context->builtin_module_refcounts[(size_t)module_index];
    if (*references <= 1u) {
        unlock_metadata(&guest_tls_metadata_lock);
        set_thread_last_error_value(context, cpu, 6u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    --*references;
    unlock_metadata(&guest_tls_metadata_lock);

    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_get_module_file_name_a(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[3];
    char module_path[STRONGHOLD_WIN32_HLE_MAX_MODULE_PATH] = {0};
    uint32_t module_base = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 3u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 12u))
        return;

    const int builtin_index = args[0] != 0u
        ? builtin_module_index_from_handle(context, args[0]) : -1;
    bool module_path_valid = false;
    if (builtin_index >= 0) {
        const char *const builtin_path =
            builtin_modules[(size_t)builtin_index].system_path;
        const size_t builtin_path_length = strlen(builtin_path);
        if (builtin_path_length >= sizeof(module_path)) {
            raise_guest_access_violation(cpu);
            return;
        }
        memcpy(module_path, builtin_path, builtin_path_length + 1u);
        module_path_valid = true;
    } else {
        lock_metadata(&guest_tls_metadata_lock, context);
        module_base = context->main_module_base;
        module_path_valid =
            module_base != 0u && context->main_module_path[0] != '\0' &&
            (args[0] == 0u || args[0] == module_base);
        if (module_path_valid)
            memcpy(module_path, context->main_module_path, sizeof(module_path));
        unlock_metadata(&guest_tls_metadata_lock);
    }

    if (!module_path_valid) {
        lock_metadata(&guest_tls_metadata_lock, context);
        *thread_last_error(context, cpu, true) = 126u; /* ERROR_MOD_NOT_FOUND */
        unlock_metadata(&guest_tls_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    if (args[1] == 0u) {
        lock_metadata(&guest_tls_metadata_lock, context);
        *thread_last_error(context, cpu, true) = 87u; /* ERROR_INVALID_PARAMETER */
        unlock_metadata(&guest_tls_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    if (args[2] == 0u) {
        lock_metadata(&guest_tls_metadata_lock, context);
        *thread_last_error(context, cpu, true) = 122u; /* ERROR_INSUFFICIENT_BUFFER */
        unlock_metadata(&guest_tls_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    size_t path_length = 0u;
    while (path_length < sizeof(module_path) &&
           module_path[path_length] != '\0')
        ++path_length;
    if (path_length == sizeof(module_path)) {
        raise_guest_access_violation(cpu);
        return;
    }

    const size_t copy_length = path_length < (size_t)args[2]
        ? path_length : (size_t)args[2] - 1u;
    for (size_t i = 0u; i < copy_length; ++i) {
        const uint64_t address = (uint64_t)args[1] + i;
        if (address > UINT32_MAX ||
            !stronghold_guest_write8(
                context->memory, (uint32_t)address,
                (uint8_t)module_path[i])) {
            raise_guest_access_violation(cpu);
            return;
        }
    }
    const uint64_t terminator_address = (uint64_t)args[1] + copy_length;
    if (terminator_address > UINT32_MAX ||
        !stronghold_guest_write8(
            context->memory, (uint32_t)terminator_address, 0u)) {
        raise_guest_access_violation(cpu);
        return;
    }

    if ((size_t)args[2] <= path_length) {
        lock_metadata(&guest_tls_metadata_lock, context);
        *thread_last_error(context, cpu, true) =
            122u; /* ERROR_INSUFFICIENT_BUFFER */
        unlock_metadata(&guest_tls_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = args[2];
        return;
    }

    cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)path_length;
}


void stronghold_win32_hle_set_current_directory_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    char requested[STRONGHOLD_WIN32_HLE_MAX_MODULE_PATH];

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args) ||
        !read_guest_ascii_string(
            context, args[0], requested, sizeof(requested))) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    /* The HD executable's startup path is derived from the virtual main
     * module path game:\\Stronghold.exe. At this milestone only the title
     * root is a proven directory; other paths remain fail-closed until the
     * platform filesystem directory probe is connected. */
    if (!ascii_case_equal(requested, "game:\\") &&
        !ascii_case_equal(requested, "game:/")) {
        lock_metadata(&guest_tls_metadata_lock, context);
        *thread_last_error(context, cpu, true) =
            120u; /* ERROR_CALL_NOT_IMPLEMENTED for unverified subdirectories */
        unlock_metadata(&guest_tls_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    lock_metadata(&guest_tls_metadata_lock, context);
    memcpy(context->current_directory, "game:\\", sizeof("game:\\"));
    context->current_directory_valid = true;
    unlock_metadata(&guest_tls_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}


void stronghold_win32_hle_get_last_error(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 0u))
        return;
    lock_metadata(&guest_tls_metadata_lock, context);
    const uint32_t result = *thread_last_error(context, cpu, false);
    unlock_metadata(&guest_tls_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

void stronghold_win32_hle_set_last_error(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    lock_metadata(&guest_tls_metadata_lock, context);
    *thread_last_error(context, cpu, true) = args[0];
    unlock_metadata(&guest_tls_metadata_lock);
}

void stronghold_win32_hle_get_process_heap(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu);
        return;
    }
    const uint32_t handle = context->process_heap_handle;
    if (!finish_stdcall(cpu, context, 0u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = handle;
}

void stronghold_win32_hle_heap_alloc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[3], address = 0u;
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 3u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 12u)) return;
    StrongholdWin32HleHeapDiagnostics *const diag = &context->heap_diagnostics;
    diag->alloc_heap_handle = args[0];
    diag->alloc_flags = args[1];
    diag->alloc_size = args[2];
    diag->alloc_result = 0u;
    diag->alloc_failure = STRONGHOLD_WIN32_HEAP_DIAG_OK;
    diag->alloc_heap_base = 0u;
    diag->alloc_heap_size = 0u;
    diag->alloc_heap_blocks = 0u;
    diag->alloc_heap_capacity = 0u;

    lock_metadata(&guest_heap_metadata_lock, context);
    StrongholdGuestHeap *const heap = resolve_heap(context, args[0]);
    if (heap == NULL) {
        diag->alloc_failure = STRONGHOLD_WIN32_HEAP_DIAG_INVALID_HANDLE;
        goto failed;
    }
    diag->alloc_heap_base = heap->guest_base;
    diag->alloc_heap_size = heap->size;
    diag->alloc_heap_blocks = (uint32_t)heap->block_count;
    diag->alloc_heap_capacity = (uint32_t)heap->block_capacity;
    if ((args[1] & ~(HEAP_NO_SERIALIZE | HEAP_ZERO_MEMORY)) != 0u) {
        diag->alloc_failure = STRONGHOLD_WIN32_HEAP_DIAG_INVALID_FLAGS;
        goto failed;
    }
    const uint32_t size = args[2] == 0u ? 1u : args[2];
    if (!stronghold_guest_heap_alloc(heap, size, 8u, &address)) {
        diag->alloc_failure = STRONGHOLD_WIN32_HEAP_DIAG_ALLOCATION_FAILED;
        goto failed;
    }
    if ((args[1] & HEAP_ZERO_MEMORY) != 0u &&
        !zero_guest_range(context->memory, address, size)) {
        (void)stronghold_guest_heap_free(heap, address);
        diag->alloc_failure = STRONGHOLD_WIN32_HEAP_DIAG_ZERO_FAILED;
        goto failed;
    }
    diag->alloc_result = address;
    diag->alloc_failure = STRONGHOLD_WIN32_HEAP_DIAG_OK;
    unlock_metadata(&guest_heap_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = address;
    return;
failed:
    unlock_metadata(&guest_heap_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_win32_hle_heap_free(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[3];
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 3u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 12u)) return;
    lock_metadata(&guest_heap_metadata_lock, context);
    StrongholdGuestHeap *const heap = resolve_heap(context, args[0]);
    const bool success = heap != NULL &&
        (args[1] & ~HEAP_NO_SERIALIZE) == 0u &&
        stronghold_guest_heap_free(heap, args[2]);
    unlock_metadata(&guest_heap_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = success ? 1u : 0u;
}

void stronghold_win32_hle_heap_realloc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[4], old_size = 0u, address = 0u;
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 4u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 16u)) return;
    lock_metadata(&guest_heap_metadata_lock, context);
    StrongholdGuestHeap *const heap = resolve_heap(context, args[0]);
    if (heap == NULL ||
        (args[1] & ~(HEAP_NO_SERIALIZE | HEAP_ZERO_MEMORY)) != 0u ||
        args[2] == 0u)
        goto failed;
    if (!stronghold_guest_heap_size(heap, args[2], &old_size))
        goto failed;
    const uint32_t new_size = args[3] == 0u ? 1u : args[3];
    if (!stronghold_guest_heap_realloc(heap, args[2], new_size, 8u, &address))
        goto failed;
    if ((args[1] & HEAP_ZERO_MEMORY) != 0u && new_size > old_size &&
        !zero_guest_range(context->memory, address + old_size,
                          new_size - old_size))
        goto failed;
    unlock_metadata(&guest_heap_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = address;
    return;
failed:
    unlock_metadata(&guest_heap_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_win32_hle_heap_size(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[3], size = UINT32_MAX;
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 3u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 12u)) return;
    lock_metadata(&guest_heap_metadata_lock, context);
    StrongholdGuestHeap *const heap = resolve_heap(context, args[0]);
    if (heap != NULL && (args[1] & ~HEAP_NO_SERIALIZE) == 0u)
        (void)stronghold_guest_heap_size(heap, args[2], &size);
    unlock_metadata(&guest_heap_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = size;
}

void stronghold_win32_hle_virtual_alloc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[4], size = 0u, address = 0u;
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 4u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 16u)) return;
    lock_metadata(&guest_heap_metadata_lock, context);
    const bool valid_protection = args[3] == HLE_PAGE_READONLY ||
        args[3] == HLE_PAGE_READWRITE || args[3] == PAGE_EXECUTE ||
        args[3] == PAGE_EXECUTE_READ ||
        args[3] == PAGE_EXECUTE_READWRITE;
    if (context->process_heap == NULL || args[0] != 0u ||
        args[1] == 0u || args[2] != MEM_COMMIT_RESERVE ||
        !valid_protection || args[1] > UINT32_MAX - (GUEST_PAGE_SIZE - 1u))
        goto failed;
    size = (args[1] + GUEST_PAGE_SIZE - 1u) & ~(GUEST_PAGE_SIZE - 1u);
    if (!stronghold_guest_heap_alloc(context->process_heap, size,
                                     GUEST_PAGE_SIZE, &address))
        goto failed;
    if (!zero_guest_range(context->memory, address, size)) {
        (void)stronghold_guest_heap_free(context->process_heap, address);
        goto failed;
    }
    unlock_metadata(&guest_heap_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = address;
    return;
failed:
    unlock_metadata(&guest_heap_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_win32_hle_virtual_free(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[3];
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 3u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 12u)) return;
    lock_metadata(&guest_heap_metadata_lock, context);
    const bool success = context->process_heap != NULL &&
        args[1] == 0u && args[2] == HLE_MEM_RELEASE &&
        stronghold_guest_heap_free(context->process_heap, args[0]);
    unlock_metadata(&guest_heap_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = success ? 1u : 0u;
}

void stronghold_win32_hle_heap_create(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[3], size = 0u, arena_address = 0u;
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 3u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 12u)) return;
    StrongholdWin32HleHeapDiagnostics *const diag = &context->heap_diagnostics;
    diag->create_flags = args[0];
    diag->create_initial_size = args[1];
    diag->create_maximum_size = args[2];
    diag->create_result = 0u;
    diag->create_failure = STRONGHOLD_WIN32_HEAP_DIAG_OK;
    diag->create_private_heap_count = 0u;
    diag->create_process_heap_handle = context->process_heap_handle;
    diag->create_process_heap_base =
        context->process_heap != NULL ? context->process_heap->guest_base : 0u;
    diag->create_process_heap_size =
        context->process_heap != NULL ? context->process_heap->size : 0u;
    diag->create_process_heap_blocks =
        context->process_heap != NULL
            ? (uint32_t)context->process_heap->block_count : 0u;
    diag->create_process_heap_capacity =
        context->process_heap != NULL
            ? (uint32_t)context->process_heap->block_capacity : 0u;

    lock_metadata(&guest_heap_metadata_lock, context);
    if (context->process_heap == NULL) {
        diag->create_failure = STRONGHOLD_WIN32_HEAP_DIAG_NO_PROCESS_HEAP;
        goto failed;
    }
    if ((args[0] & ~HEAP_NO_SERIALIZE) != 0u) {
        diag->create_failure = STRONGHOLD_WIN32_HEAP_DIAG_INVALID_FLAGS;
        goto failed;
    }
    if (args[2] != 0u) {
        size = args[2];
        if (args[1] > size) {
            diag->create_failure = STRONGHOLD_WIN32_HEAP_DIAG_MAXIMUM_BELOW_INITIAL;
            goto failed;
        }
    } else {
        size = args[1] > DEFAULT_PRIVATE_HEAP_SIZE
            ? args[1] : DEFAULT_PRIVATE_HEAP_SIZE;
    }
    if (size == 0u || size > MAX_PRIVATE_HEAP_SIZE ||
        size > UINT32_MAX - (GUEST_PAGE_SIZE - 1u)) {
        diag->create_failure = STRONGHOLD_WIN32_HEAP_DIAG_INVALID_SIZE;
        goto failed;
    }
    size = (size + GUEST_PAGE_SIZE - 1u) & ~(GUEST_PAGE_SIZE - 1u);
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_PRIVATE_HEAPS; ++i) {
        StrongholdWin32HlePrivateHeap *const slot = &context->private_heaps[i];
        if (slot->active) {
            ++diag->create_private_heap_count;
            continue;
        }
        if (!stronghold_guest_heap_alloc(context->process_heap, size,
                                         GUEST_PAGE_SIZE, &arena_address)) {
            diag->create_failure = STRONGHOLD_WIN32_HEAP_DIAG_PROCESS_HEAP_EXHAUSTED;
            goto failed;
        }
        if (!stronghold_guest_heap_init(
                &slot->heap, context->memory, arena_address, size,
                slot->blocks, STRONGHOLD_WIN32_HLE_PRIVATE_HEAP_BLOCKS)) {
            (void)stronghold_guest_heap_free(context->process_heap, arena_address);
            diag->create_failure = STRONGHOLD_WIN32_HEAP_DIAG_PRIVATE_HEAP_INIT_FAILED;
            goto failed;
        }
        slot->handle = 0x48450000u | (uint32_t)(i + 1u);
        slot->arena_address = arena_address;
        slot->arena_size = size;
        slot->active = true;
        diag->create_result = slot->handle;
        diag->create_failure = STRONGHOLD_WIN32_HEAP_DIAG_OK;
        const uint32_t created_handle = slot->handle;
        unlock_metadata(&guest_heap_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = created_handle;
        return;
    }
    diag->create_failure = STRONGHOLD_WIN32_HEAP_DIAG_NO_PRIVATE_SLOT;
failed:
    unlock_metadata(&guest_heap_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_win32_hle_heap_destroy(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 4u)) return;
    lock_metadata(&guest_heap_metadata_lock, context);
    if (context->process_heap == NULL ||
        args[0] == context->process_heap_handle) {
        unlock_metadata(&guest_heap_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_PRIVATE_HEAPS; ++i) {
        StrongholdWin32HlePrivateHeap *const slot = &context->private_heaps[i];
        if (slot->active && slot->handle == args[0]) {
            if (!stronghold_guest_heap_free(context->process_heap,
                                            slot->arena_address)) {
                unlock_metadata(&guest_heap_metadata_lock);
                cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
                return;
            }
            memset(slot, 0, sizeof(*slot));
            unlock_metadata(&guest_heap_metadata_lock);
            cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
            return;
        }
    }
    unlock_metadata(&guest_heap_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

static uint32_t *thread_last_error(
    StrongholdWin32HleContext *context,
    StrongholdX86CpuState *cpu,
    bool create)
{
    if (context == NULL)
        return NULL;
    StrongholdWin32HleTlsThread *const thread =
        find_tls_thread(context, cpu != NULL ? cpu->thread_id : 1u, create);
    return thread != NULL ? &thread->last_error : &context->last_error;
}

static StrongholdWin32HleTlsThread *find_tls_thread(
    StrongholdWin32HleContext *context,
    uint32_t thread_id,
    bool create)
{
    if (context == NULL)
        return NULL;
    if (thread_id == 0u)
        thread_id = 1u;
    StrongholdWin32HleTlsThread *empty = NULL;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_TLS_THREADS; ++i) {
        StrongholdWin32HleTlsThread *const slot = &context->tls_threads[i];
        if (slot->active && slot->thread_id == thread_id)
            return slot;
        if (!slot->active && empty == NULL)
            empty = slot;
    }
    if (!create || empty == NULL)
        return NULL;
    memset(empty, 0, sizeof(*empty));
    empty->thread_id = thread_id;
    empty->active = true;
    return empty;
}

/*
 * The original Stronghold CRT resolves FlsAlloc dynamically and falls back
 * to its raw guest thunk at 0x0053EE75, which wraps imported TlsAlloc. Its
 * common resolver then calls DecodePointer on that raw, unencoded thunk.
 * A synthetic XOR transform corrupts this valid function pointer before
 * the indirect call. Use an identity transform for both APIs: round-trip and
 * raw function-pointer semantics are preserved, but Windows pointer secrecy
 * is not emulated by this compatibility shim.
 */
static void stronghold_win32_hle_transform_pointer(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];

    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL ||
        !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    cpu->gpr[STRONGHOLD_X86_EAX] = args[0];
}

void stronghold_win32_hle_encode_pointer(StrongholdX86CpuState *cpu)
{
    stronghold_win32_hle_transform_pointer(cpu);
}

void stronghold_win32_hle_decode_pointer(StrongholdX86CpuState *cpu)
{
    stronghold_win32_hle_transform_pointer(cpu);
}


void stronghold_win32_hle_tls_alloc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    if (cpu == NULL) return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu); return;
    }
    ++context->tls_diagnostics.alloc_calls;
    context->tls_diagnostics.alloc_entry_eip = cpu->eip;
    context->tls_diagnostics.alloc_entry_esp =
        cpu->gpr[STRONGHOLD_X86_ESP];
    context->tls_diagnostics.alloc_return_address = 0u;
    (void)stronghold_guest_read32(
        context->memory, context->tls_diagnostics.alloc_entry_esp,
        &context->tls_diagnostics.alloc_return_address);
    if (!finish_stdcall(cpu, context, 0u)) return;
    lock_metadata(&guest_tls_metadata_lock, context);
    for (uint32_t i = 0u; i < STRONGHOLD_WIN32_HLE_TLS_SLOTS; ++i) {
        if (!context->tls_used[i]) {
            context->tls_used[i] = true;
            /* TLS and FLS are separate namespaces; do not touch FLS metadata. */
            context->tls_diagnostics.alloc_last_result = i;
            *thread_last_error(context, cpu, true) = 0u;
            unlock_metadata(&guest_tls_metadata_lock);
            cpu->gpr[STRONGHOLD_X86_EAX] = i;
            return;
        }
    }
    context->tls_diagnostics.alloc_last_result = UINT32_MAX;
    *thread_last_error(context, cpu, true) = 8u;
    unlock_metadata(&guest_tls_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_MAX;
}

void stronghold_win32_hle_tls_free(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 4u)) return;
    lock_metadata(&guest_tls_metadata_lock, context);
    if (args[0] >= STRONGHOLD_WIN32_HLE_TLS_SLOTS ||
        !context->tls_used[args[0]]) {
        *thread_last_error(context, cpu, true) = 87u;
        unlock_metadata(&guest_tls_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    context->tls_used[args[0]] = false;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_TLS_THREADS; ++i)
        context->tls_threads[i].values[args[0]] = 0u;
    *thread_last_error(context, cpu, true) = 0u;
    unlock_metadata(&guest_tls_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_tls_get_value(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1], value = 0u;
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 4u)) return;
    lock_metadata(&guest_tls_metadata_lock, context);
    ++context->tls_diagnostics.get_calls;
    context->tls_diagnostics.get_last_index = args[0];
    context->tls_diagnostics.get_last_valid =
        args[0] < STRONGHOLD_WIN32_HLE_TLS_SLOTS &&
        context->tls_used[args[0]] ? 1u : 0u;
    if (context->tls_diagnostics.get_last_valid == 0u) {
        context->tls_diagnostics.get_last_error = 87u;
        context->tls_diagnostics.get_last_value = 0u;
        *thread_last_error(context, cpu, true) = 87u;
    } else {
        StrongholdWin32HleTlsThread *const thread =
            find_tls_thread(context, cpu->thread_id, false);
        if (thread != NULL)
            value = thread->values[args[0]];
        context->tls_diagnostics.get_last_error = 0u;
        context->tls_diagnostics.get_last_value = value;
        *thread_last_error(context, cpu, true) = 0u;
    }
    unlock_metadata(&guest_tls_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = value;
}

void stronghold_win32_hle_tls_set_value(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 8u)) return;
    lock_metadata(&guest_tls_metadata_lock, context);
    ++context->tls_diagnostics.set_calls;
    context->tls_diagnostics.set_last_index = args[0];
    context->tls_diagnostics.set_last_value = args[1];
    context->tls_diagnostics.set_last_result = 0u;
    if (args[0] >= STRONGHOLD_WIN32_HLE_TLS_SLOTS ||
        !context->tls_used[args[0]]) {
        *thread_last_error(context, cpu, true) = 87u;
        unlock_metadata(&guest_tls_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    StrongholdWin32HleTlsThread *const thread =
        find_tls_thread(context, cpu->thread_id, true);
    if (thread == NULL) {
        *thread_last_error(context, cpu, true) = 8u;
        unlock_metadata(&guest_tls_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    thread->values[args[0]] = args[1];
    context->tls_diagnostics.set_last_result = 1u;
    *thread_last_error(context, cpu, true) = 0u;
    unlock_metadata(&guest_tls_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

/*
 * Fiber-local storage shares the bounded per-logical-thread value table with
 * TLS, but retains the guest cleanup callback for the future guest-thread
 * teardown path. FlsFree follows Windows semantics and does not invoke it.
 */
void stronghold_win32_hle_fls_alloc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    lock_metadata(&guest_tls_metadata_lock, context);
    ++context->fls_diagnostics.alloc_calls;
    context->fls_diagnostics.alloc_last_callback = args[0];
    unlock_metadata(&guest_tls_metadata_lock);
    if (!finish_stdcall(cpu, context, 4u)) return;

    /* Win32 TLS and FLS allocate from independent index namespaces. */
    lock_metadata(&guest_tls_metadata_lock, context);
    for (uint32_t i = 0u; i < STRONGHOLD_WIN32_HLE_TLS_SLOTS; ++i) {
        if (!context->fls_used[i]) {
            context->fls_used[i] = true;
            context->fls_callbacks[i] = args[0];
            context->fls_diagnostics.alloc_last_result = i;
            *thread_last_error(context, cpu, true) = 0u;
            unlock_metadata(&guest_tls_metadata_lock);
            cpu->gpr[STRONGHOLD_X86_EAX] = i;
            return;
        }
    }
    context->fls_diagnostics.alloc_last_result = UINT32_MAX;
    *thread_last_error(context, cpu, true) = 8u;
    unlock_metadata(&guest_tls_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_MAX;
}

void stronghold_win32_hle_fls_free(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 4u)) return;
    lock_metadata(&guest_tls_metadata_lock, context);
    ++context->fls_diagnostics.free_calls;
    context->fls_diagnostics.free_last_index = args[0];
    if (args[0] >= STRONGHOLD_WIN32_HLE_TLS_SLOTS || !context->fls_used[args[0]]) {
        context->fls_diagnostics.free_last_result = 0u;
        *thread_last_error(context, cpu, true) = 87u;
        unlock_metadata(&guest_tls_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    context->fls_used[args[0]] = false;
    context->fls_callbacks[args[0]] = 0u;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_TLS_THREADS; ++i)
        context->tls_threads[i].fls_values[args[0]] = 0u;
    context->fls_diagnostics.free_last_result = 1u;
    *thread_last_error(context, cpu, true) = 0u;
    unlock_metadata(&guest_tls_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_fls_get_value(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1], value = 0u;
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 4u)) return;
    lock_metadata(&guest_tls_metadata_lock, context);
    ++context->fls_diagnostics.get_calls;
    if (args[0] >= STRONGHOLD_WIN32_HLE_TLS_SLOTS || !context->fls_used[args[0]]) {
        *thread_last_error(context, cpu, true) = 87u;
    } else {
        StrongholdWin32HleTlsThread *const thread =
            find_tls_thread(context, cpu->thread_id, false);
        if (thread != NULL) value = thread->fls_values[args[0]];
        *thread_last_error(context, cpu, true) = 0u;
    }
    unlock_metadata(&guest_tls_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = value;
}

void stronghold_win32_hle_fls_set_value(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (cpu == NULL) return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 8u)) return;
    lock_metadata(&guest_tls_metadata_lock, context);
    ++context->fls_diagnostics.set_calls;
    if (args[0] >= STRONGHOLD_WIN32_HLE_TLS_SLOTS || !context->fls_used[args[0]]) {
        *thread_last_error(context, cpu, true) = 87u;
        unlock_metadata(&guest_tls_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    StrongholdWin32HleTlsThread *const thread =
        find_tls_thread(context, cpu->thread_id, true);
    if (thread == NULL) {
        *thread_last_error(context, cpu, true) = 8u;
        unlock_metadata(&guest_tls_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    thread->fls_values[args[0]] = args[1];
    *thread_last_error(context, cpu, true) = 0u;
    unlock_metadata(&guest_tls_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

/*
 * The guest executable probes PF_FLOATING_POINT_PRECISION_ERRATA (feature 0)
 * through GetProcAddress during CRT startup.  The x86 guest is translated on
 * Xenon; this compatibility profile does not advertise optional x86 CPU
 * features that the target processor does not natively provide.  In
 * particular, feature 0 is not present.  Windows specifies FALSE for an
 * unsupported feature and does not define a LastError side effect.
 */
void stronghold_win32_hle_is_processor_feature_present(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    (void)args[0];
    if (!finish_stdcall(cpu, context, 4u))
        return;

    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

void stronghold_win32_hle_get_current_thread_id(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu);
        return;
    }
    const uint32_t thread_id = cpu->thread_id == 0u ? 1u : cpu->thread_id;
    if (!finish_stdcall(cpu, context, 0u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = thread_id;
}

static void finish_noarg_u32(
    StrongholdX86CpuState *cpu, uint32_t value)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 0u))
        return;
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = value;
}

void stronghold_win32_hle_get_acp(StrongholdX86CpuState *cpu)
{
    finish_noarg_u32(cpu, 1251u);
}

void stronghold_win32_hle_get_oemcp(StrongholdX86CpuState *cpu)
{
    finish_noarg_u32(cpu, 437u);
}

void stronghold_win32_hle_get_cp_info(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    uint8_t info[20] = {0u};

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }

    const uint32_t code_page = stronghold_normalize_code_page(args[0]);
    if (args[1] == 0u || !stronghold_code_page_supported(code_page)) {
        if (!finish_stdcall(cpu, context, 8u))
            return;
        set_thread_last_error_value(context, cpu, 87u); /* ERROR_INVALID_PARAMETER */
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    if (!stronghold_guest_memory_contains(context->memory, args[1], sizeof(info))) {
        raise_guest_access_violation(cpu);
        return;
    }

    /* CPINFO is DWORD MaxCharSize, DefaultChar[2], LeadByte[12],
     * followed by x86 structure alignment. This profile supports SBCS
     * CP1251/CP437 and UTF-8; none of them has DBCS lead-byte ranges. */
    info[0] = (uint8_t)(code_page == 65001u ? 4u : 1u);
    info[4] = (uint8_t)'?';

    if (!finish_stdcall(cpu, context, 8u))
        return;
    if (!stronghold_guest_write_bytes(context->memory, args[1], info, sizeof(info))) {
        raise_guest_access_violation(cpu);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_is_valid_code_page(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    cpu->gpr[STRONGHOLD_X86_EAX] =
        stronghold_code_page_supported(args[0]) ? 1u : 0u;
}

void stronghold_win32_hle_get_user_default_lcid(StrongholdX86CpuState *cpu)
{
    finish_noarg_u32(cpu, 0x0419u);
}

void stronghold_win32_hle_get_system_default_lcid(StrongholdX86CpuState *cpu)
{
    /* The bundled Russian Windows profile uses Russian user locale while
     * retaining the English system locale, matching the verified PC port. */
    finish_noarg_u32(cpu, 0x0409u);
}

/* ---- ANSI locale and CP1251 string APIs ----
 * This title runs with ACP 1251 and user LCID 0x0419. The byte-oriented
 * routines below intentionally operate on guest bytes; they never reinterpret
 * an x86 guest pointer as a host pointer or depend on the host locale. */
enum {
    WIN32_ERROR_NOT_ENOUGH_MEMORY = 8u,
    WIN32_ERROR_INVALID_HANDLE = 6u,
    WIN32_ERROR_INVALID_PARAMETER = 87u,
    WIN32_ERROR_INSUFFICIENT_BUFFER = 122u,
    WIN32_ERROR_PROC_NOT_FOUND = 127u,
    WIN32_ERROR_NOT_SUPPORTED = 50u,
    WIN32_ERROR_INVALID_FLAGS = 1004u,
    WIN32_CTYPE1 = 1u,
    WIN32_C1_UPPER = 0x0001u,
    WIN32_C1_LOWER = 0x0002u,
    WIN32_C1_DIGIT = 0x0004u,
    WIN32_C1_SPACE = 0x0008u,
    WIN32_C1_PUNCT = 0x0010u,
    WIN32_C1_CNTRL = 0x0020u,
    WIN32_C1_BLANK = 0x0040u,
    WIN32_C1_XDIGIT = 0x0080u,
    WIN32_C1_ALPHA = 0x0100u,
    WIN32_NORM_IGNORECASE = 0x00000001u,
    WIN32_LCMAP_LOWERCASE = 0x00000100u,
    WIN32_LCMAP_UPPERCASE = 0x00000200u,
    WIN32_LOCALE_NOUSEROVERRIDE = 0x80000000u,
    WIN32_LOCALE_USE_CP_ACP = 0x40000000u,
    WIN32_LOCALE_RETURN_NUMBER = 0x20000000u,
    WIN32_CSTR_LESS_THAN = 1u,
    WIN32_CSTR_EQUAL = 2u,
    WIN32_CSTR_GREATER_THAN = 3u
};

static bool locale_lcid_supported(uint32_t lcid)
{
    return lcid == 0x0419u || lcid == 0x0409u;
}

static uint8_t cp1251_upper(uint8_t value)
{
    if (value >= (uint8_t)'a' && value <= (uint8_t)'z')
        return (uint8_t)(value - ((uint8_t)'a' - (uint8_t)'A'));
    if (value >= 0xE0u)
        return (uint8_t)(value - 0x20u);
    if (value == 0xB8u)
        return 0xA8u;
    return value;
}

static uint8_t cp1251_lower(uint8_t value)
{
    if (value >= (uint8_t)'A' && value <= (uint8_t)'Z')
        return (uint8_t)(value + ((uint8_t)'a' - (uint8_t)'A'));
    if (value >= 0xC0u && value <= 0xDFu)
        return (uint8_t)(value + 0x20u);
    if (value == 0xA8u)
        return 0xB8u;
    return value;
}

static uint16_t cp1251_ctype1(uint8_t value)
{
    if (value == 0u || value < 0x20u || value == 0x7Fu)
        return WIN32_C1_CNTRL;
    if (value == (uint8_t)' ' || value == (uint8_t)'\t')
        return WIN32_C1_SPACE | WIN32_C1_BLANK;
    if (value == (uint8_t)'\r' || value == (uint8_t)'\n' ||
        value == (uint8_t)'\v' || value == (uint8_t)'\f')
        return WIN32_C1_SPACE;
    if (value >= (uint8_t)'0' && value <= (uint8_t)'9')
        return WIN32_C1_DIGIT |
            ((value <= (uint8_t)'9') ? WIN32_C1_XDIGIT : 0u);
    if ((value >= (uint8_t)'A' && value <= (uint8_t)'Z') ||
        (value >= (uint8_t)'a' && value <= (uint8_t)'z'))
        return WIN32_C1_ALPHA |
            ((value >= (uint8_t)'A' && value <= (uint8_t)'Z')
                ? WIN32_C1_UPPER : WIN32_C1_LOWER) |
            (((value >= (uint8_t)'A' && value <= (uint8_t)'F') ||
              (value >= (uint8_t)'a' && value <= (uint8_t)'f'))
                ? WIN32_C1_XDIGIT : 0u);
    if ((value >= 0xC0u && value <= 0xDFu) || value == 0xA8u)
        return WIN32_C1_ALPHA | WIN32_C1_UPPER;
    if (value >= 0xE0u || value == 0xB8u)
        return WIN32_C1_ALPHA | WIN32_C1_LOWER;
    if (value < 0x80u)
        return WIN32_C1_PUNCT;
    return 0u;
}

/* cch == -1 means NUL-terminated. include_nul controls whether that terminator
 * is part of the output sequence (GetStringTypeA/LCMapStringA include it;
 * CompareStringA compares only the characters before it). */
static bool read_guest_ansi_span(
    const StrongholdWin32HleContext *context,
    uint32_t guest_va,
    int32_t cch,
    bool include_nul,
    uint8_t *destination,
    size_t capacity,
    size_t *written)
{
    if (written != NULL)
        *written = 0u;
    if (context == NULL || context->memory == NULL || guest_va == 0u ||
        destination == NULL || capacity == 0u || written == NULL)
        return false;
    if (cch == -1) {
        for (size_t i = 0u; i < capacity; ++i) {
            const uint64_t address = (uint64_t)guest_va + i;
            uint8_t value = 0u;
            if (address > UINT32_MAX ||
                !stronghold_guest_read8(
                    context->memory, (uint32_t)address, &value))
                return false;
            if (value == 0u) {
                if (include_nul) {
                    destination[i] = 0u;
                    *written = i + 1u;
                } else {
                    *written = i;
                }
                return true;
            }
            destination[i] = value;
        }
        return false;
    }
    if (cch <= 0 || (size_t)cch > capacity)
        return false;
    if (!stronghold_guest_read_bytes(
            context->memory, guest_va, destination, (size_t)cch))
        return false;
    *written = (size_t)cch;
    return true;
}

static void locale_api_error(
    StrongholdWin32HleContext *context,
    StrongholdX86CpuState *cpu,
    uint32_t error)
{
    set_thread_last_error_value(context, cpu, error);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

static bool locale_value(
    uint32_t lcid,
    uint32_t type,
    const uint8_t **text,
    size_t *text_bytes,
    uint32_t *numeric,
    bool *is_numeric)
{
    static const uint8_t ru_language[] = "Russian (Russia)";
    static const uint8_t en_language[] = "English (United States)";
    static const uint8_t ru_native_language[] = {
        0xF0,0xF3,0xF1,0xF1,0xEA,0xE8,0xE9,0x00
    };
    static const uint8_t en_native_language[] = "English";
    static const uint8_t ru_country[] = "Russia";
    static const uint8_t en_country[] = "United States";
    static const uint8_t ru_native_country[] = {
        0xD0,0xCE,0xD1,0xD1,0xC8,0xDF,0x00
    };
    static const uint8_t ru_abbrev_lang[] = "RUS";
    static const uint8_t en_abbrev_lang[] = "ENU";
    static const uint8_t ru_abbrev_country[] = "RUS";
    static const uint8_t en_abbrev_country[] = "USA";
    static const uint8_t ru_lang_id[] = "0419";
    static const uint8_t en_lang_id[] = "0409";
    static const uint8_t ru_country_id[] = "7";
    static const uint8_t en_country_id[] = "1";
    static const uint8_t ru_cp[] = "1251";
    static const uint8_t en_cp[] = "1252";
    static const uint8_t zero_text[] = "0";
    static const uint8_t three_text[] = "3";
    static const uint8_t eight_text[] = "8";
    static const uint8_t list_sep[] = ";";
    static const uint8_t decimal_ru[] = ",";
    static const uint8_t decimal_en[] = ".";
    static const uint8_t group_ru[] = {0xA0,0x00};
    static const uint8_t group_en[] = ",";
    static const uint8_t grouping[] = "3;0";
    static const uint8_t digits[] = "2";
    static const uint8_t leading_zero[] = "1";
    static const uint8_t native_digits[] = "0123456789";
    static const uint8_t ruble[] = {0xF0,0x2E,0x00};
    static const uint8_t dollar[] = "$";
    static const uint8_t rub_code[] = "RUB";
    static const uint8_t usd_code[] = "USD";
    static const uint8_t date_sep_ru[] = ".";
    static const uint8_t date_sep_en[] = "/";
    static const uint8_t time_sep[] = ":";
    static const uint8_t short_date_ru[] = "dd.MM.yyyy";
    static const uint8_t short_date_en[] = "M/d/yyyy";
    static const uint8_t long_date_ru[] = {
        'd',' ','M','M','M','M',' ','y','y','y','y',' ','\'',0xE3,0x2E,'\'',0x00
    };
    static const uint8_t long_date_en[] = "dddd, MMMM d, yyyy";
    static const uint8_t time_format[] = "H:mm:ss";

    if (text == NULL || text_bytes == NULL || numeric == NULL ||
        is_numeric == NULL || !locale_lcid_supported(lcid))
        return false;
    *text = NULL;
    *text_bytes = 0u;
    *numeric = 0u;
    *is_numeric = false;

    const bool russian = lcid == 0x0419u;
    const uint8_t *value = NULL;
    switch (type) {
    case 0x0001u: value = russian ? ru_lang_id : en_lang_id; break; /* ILANGUAGE */
    case 0x0002u: value = russian ? ru_language : en_language; break; /* SLANGUAGE */
    case 0x0003u: value = russian ? ru_abbrev_lang : en_abbrev_lang; break;
    case 0x0004u: value = russian ? ru_native_language : en_native_language; break;
    case 0x0005u: value = russian ? ru_country_id : en_country_id; break;
    case 0x0006u: value = russian ? ru_country : en_country; break;
    case 0x0007u: value = russian ? ru_abbrev_country : en_abbrev_country; break;
    case 0x0008u: value = russian ? ru_native_country : en_country; break;
    case 0x0009u:
        value = russian ? ru_lang_id : en_lang_id;
        *numeric = russian ? 0x0419u : 0x0409u;
        *is_numeric = true;
        break;
    case 0x000Au:
        value = russian ? ru_country_id : en_country_id;
        *numeric = russian ? 7u : 1u;
        *is_numeric = true;
        break;
    case 0x000Bu:
        value = russian ? ru_cp : en_cp;
        *numeric = russian ? 1251u : 1252u;
        *is_numeric = true;
        break;
    case 0x000Cu: value = list_sep; break;
    case 0x000Du: value = zero_text; *numeric = 0u; *is_numeric = true; break; /* metric */
    case 0x000Eu: value = russian ? decimal_ru : decimal_en; break;
    case 0x000Fu: value = russian ? group_ru : group_en; break;
    case 0x0010u: value = grouping; break;
    case 0x0011u: value = digits; *numeric = 2u; *is_numeric = true; break;
    case 0x0012u: value = leading_zero; *numeric = 1u; *is_numeric = true; break;
    case 0x0013u: value = native_digits; break;
    case 0x0014u: value = russian ? ruble : dollar; break;
    case 0x0015u: value = russian ? rub_code : usd_code; break;
    case 0x0016u: value = russian ? decimal_ru : decimal_en; break;
    case 0x0017u: value = russian ? group_ru : group_en; break;
    case 0x0018u: value = grouping; break;
    case 0x0019u: value = digits; *numeric = 2u; *is_numeric = true; break;
    case 0x001Au: value = digits; *numeric = 2u; *is_numeric = true; break;
    case 0x001Bu:
        value = russian ? three_text : zero_text;
        *numeric = russian ? 3u : 0u;
        *is_numeric = true;
        break;
    case 0x001Cu:
        value = russian ? eight_text : zero_text;
        *numeric = russian ? 8u : 0u;
        *is_numeric = true;
        break;
    case 0x001Du: value = russian ? date_sep_ru : date_sep_en; break;
    case 0x001Eu: value = time_sep; break;
    case 0x001Fu: value = russian ? short_date_ru : short_date_en; break;
    case 0x0020u: value = russian ? long_date_ru : long_date_en; break;
    case 0x1003u: value = time_format; break;
    default:
        return false;
    }
    if (value != NULL) {
        size_t length = 0u;
        while (value[length] != 0u)
            ++length;
        *text = value;
        *text_bytes = length + 1u;
    }
    return true;
}

void stronghold_win32_hle_get_locale_info_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[4];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 4u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 16u))
        return;

    const uint32_t lcid = args[0] == 0u ? 0x0419u : args[0];
    const uint32_t flags = args[1] & 0xE0000000u;
    const uint32_t type = args[1] & 0x00FFFFFFu;
    if (!locale_lcid_supported(lcid) ||
        (args[1] & ~(0xE0000000u | 0x00FFFFFFu)) != 0u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }

    const uint8_t *text = NULL;
    size_t text_bytes = 0u;
    uint32_t numeric = 0u;
    bool is_numeric = false;
    if (!locale_value(
            lcid, type, &text, &text_bytes, &numeric, &is_numeric)) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
        return;
    }

    if ((flags & WIN32_LOCALE_RETURN_NUMBER) != 0u) {
        if (!is_numeric) {
            locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
            return;
        }
        if (args[3] == 0u) {
            cpu->gpr[STRONGHOLD_X86_EAX] = sizeof(uint32_t);
            set_thread_last_error_value(context, cpu, 0u);
            return;
        }
        if (args[2] == 0u) {
            locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
            return;
        }
        if (args[3] < sizeof(uint32_t)) {
            locale_api_error(context, cpu, WIN32_ERROR_INSUFFICIENT_BUFFER);
            return;
        }
        if (!stronghold_guest_write32(context->memory, args[2], numeric)) {
            raise_guest_access_violation(cpu);
            return;
        }
        set_thread_last_error_value(context, cpu, 0u);
        cpu->gpr[STRONGHOLD_X86_EAX] = sizeof(uint32_t);
        return;
    }

    if (text == NULL || text_bytes == 0u || text_bytes > UINT32_MAX) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
        return;
    }
    if (args[3] == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)text_bytes;
        set_thread_last_error_value(context, cpu, 0u);
        return;
    }
    if (args[2] == 0u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }
    if ((size_t)args[3] < text_bytes) {
        locale_api_error(context, cpu, WIN32_ERROR_INSUFFICIENT_BUFFER);
        return;
    }
    if (!stronghold_guest_write_bytes(
            context->memory, args[2], text, text_bytes)) {
        raise_guest_access_violation(cpu);
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)text_bytes;
}

void stronghold_win32_hle_is_valid_locale(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;
    if ((args[1] & ~3u) != 0u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] =
        locale_lcid_supported(args[0]) ? 1u : 0u;
}

static bool invoke_guest_stdcall_callback1(
    StrongholdX86CpuState *source,
    uint32_t callback_va,
    uint32_t argument,
    uint32_t *callback_result)
{
    if (source == NULL || source->memory == NULL ||
        source->dispatch == NULL || callback_va == 0u ||
        source->exception_code != 0u)
        return false;

    const uint32_t original_esp =
        source->gpr[STRONGHOLD_X86_ESP];
    const uint32_t synthetic_return_va = UINT32_MAX;
    StrongholdX86CpuState callback_cpu = *source;
    callback_cpu.exception_code = 0u;

    /* EnumLocalesProc is CALLBACK/STDCall with one LPSTR argument. */
    if (!stronghold_x86_push32(
            &callback_cpu, source->memory, argument) ||
        !stronghold_x86_push32(
            &callback_cpu, source->memory, synthetic_return_va))
        return false;

    callback_cpu.eip = callback_va;
    const StrongholdRecompDispatchResult dispatch_result =
        stronghold_recomp_invoke(
            source->dispatch, callback_va, &callback_cpu);

    /* A missing lifted callback, fault, wrong return VA, or bad ESP is not
     * reported as a successful locale enumeration. */
    if (dispatch_result != STRONGHOLD_RECOMP_DISPATCH_OK ||
        callback_cpu.exception_code != 0u ||
        callback_cpu.eip != synthetic_return_va ||
        callback_cpu.gpr[STRONGHOLD_X86_ESP] != original_esp)
        return false;

    if (callback_result != NULL)
        *callback_result = callback_cpu.gpr[STRONGHOLD_X86_EAX];
    return true;
}

void stronghold_win32_hle_enum_system_locales_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;

    /* LCID_SUPPORTED is the documented default when dwFlags is zero.
     * LCID_INSTALLED and LCID_SUPPORTED are mutually exclusive. We have no
     * alternate-sort locales in this profile, so those IDs are not fabricated. */
    const uint32_t flags = args[1] == 0u ? 2u : args[1];
    if (args[0] == 0u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }
    if ((flags & ~7u) != 0u || (flags & 3u) == 3u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
        return;
    }
    if (context->process_heap == NULL || cpu->dispatch == NULL) {
        locale_api_error(context, cpu, WIN32_ERROR_NOT_SUPPORTED);
        return;
    }

    /* LCID_ALTERNATE_SORTS by itself has no entries in this build. */
    if ((flags & 3u) == 0u) {
        set_thread_last_error_value(context, cpu, 0u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
        return;
    }

    uint32_t locale_name_va = 0u;
    if (!stronghold_guest_heap_alloc(
            context->process_heap, 9u, 1u, &locale_name_va)) {
        locale_api_error(context, cpu, WIN32_ERROR_NOT_ENOUGH_MEMORY);
        return;
    }

    static const uint8_t locale_names[2][9] = {
        { '0','0','0','0','0','4','1','9',0u },
        { '0','0','0','0','0','4','0','9',0u }
    };
    bool callback_path_ok = true;
    uint32_t callback_error = WIN32_ERROR_PROC_NOT_FOUND;
    for (size_t i = 0u; i < 2u; ++i) {
        if (!stronghold_guest_write_bytes(
                context->memory, locale_name_va,
                locale_names[i], sizeof(locale_names[i]))) {
            callback_path_ok = false;
            callback_error = WIN32_ERROR_INVALID_PARAMETER;
            break;
        }

        uint32_t continue_enumeration = 0u;
        if (!invoke_guest_stdcall_callback1(
                cpu, args[0], locale_name_va, &continue_enumeration)) {
            callback_path_ok = false;
            break;
        }
        if (continue_enumeration == 0u)
            break;
    }

    const bool freed = stronghold_guest_heap_free(
        context->process_heap, locale_name_va);
    if (!callback_path_ok) {
        locale_api_error(context, cpu, callback_error);
        return;
    }
    if (!freed) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_HANDLE);
        return;
    }

    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

static bool compare_locale_bytes(
    const uint8_t *left, size_t left_count,
    const uint8_t *right, size_t right_count,
    uint32_t flags, uint32_t *result)
{
    if (left == NULL || right == NULL || result == NULL ||
        (flags & ~WIN32_NORM_IGNORECASE) != 0u)
        return false;
    const size_t common = left_count < right_count
        ? left_count : right_count;
    for (size_t i = 0u; i < common; ++i) {
        uint8_t a = left[i];
        uint8_t b = right[i];
        if ((flags & WIN32_NORM_IGNORECASE) != 0u) {
            a = cp1251_upper(a);
            b = cp1251_upper(b);
        }
        if (a < b) {
            *result = WIN32_CSTR_LESS_THAN;
            return true;
        }
        if (a > b) {
            *result = WIN32_CSTR_GREATER_THAN;
            return true;
        }
    }
    *result = left_count < right_count ? WIN32_CSTR_LESS_THAN :
        (left_count > right_count ? WIN32_CSTR_GREATER_THAN :
            WIN32_CSTR_EQUAL);
    return true;
}

void stronghold_win32_hle_compare_string_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[6];
    uint8_t left[4096], right[4096];
    size_t left_count = 0u, right_count = 0u;
    uint32_t result = 0u;
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 6u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 24u))
        return;
    const uint32_t lcid = args[0] == 0u ? 0x0419u : args[0];
    if (!locale_lcid_supported(lcid) ||
        (args[1] != 0u && args[1] != WIN32_NORM_IGNORECASE)) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
        return;
    }
    if (!read_guest_ansi_span(
            context, args[2], (int32_t)args[3], false,
            left, sizeof(left), &left_count) ||
        !read_guest_ansi_span(
            context, args[4], (int32_t)args[5], false,
            right, sizeof(right), &right_count)) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }
    if (!compare_locale_bytes(
            left, left_count, right, right_count, args[1], &result)) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

void stronghold_win32_hle_get_string_type_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[5];
    uint8_t source[4096];
    size_t source_count = 0u;
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 5u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 20u))
        return;
    const uint32_t lcid = args[0] == 0u ? 0x0419u : args[0];
    if (!locale_lcid_supported(lcid) || args[1] != WIN32_CTYPE1) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
        return;
    }
    if (!read_guest_ansi_span(
            context, args[2], (int32_t)args[3], true,
            source, sizeof(source), &source_count) ||
        args[4] == 0u ||
        source_count > UINT32_MAX / 2u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }
    for (size_t i = 0u; i < source_count; ++i) {
        const uint64_t out_address = (uint64_t)args[4] + i * 2u;
        if (out_address > UINT32_MAX ||
            !stronghold_guest_write16(
                context->memory, (uint32_t)out_address,
                cp1251_ctype1(source[i]))) {
            raise_guest_access_violation(cpu);
            return;
        }
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_lcmap_string_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[6];
    uint8_t source[4096], mapped[4096];
    size_t source_count = 0u;
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 6u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 24u))
        return;
    const uint32_t lcid = args[0] == 0u ? 0x0419u : args[0];
    const uint32_t flags = args[1];
    if (!locale_lcid_supported(lcid) ||
        (flags != 0u && flags != WIN32_LCMAP_LOWERCASE &&
         flags != WIN32_LCMAP_UPPERCASE)) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
        return;
    }
    if (!read_guest_ansi_span(
            context, args[2], (int32_t)args[3], true,
            source, sizeof(source), &source_count)) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }
    for (size_t i = 0u; i < source_count; ++i) {
        mapped[i] = flags == WIN32_LCMAP_LOWERCASE
            ? cp1251_lower(source[i])
            : (flags == WIN32_LCMAP_UPPERCASE
                ? cp1251_upper(source[i]) : source[i]);
    }
    if (args[5] == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)source_count;
        set_thread_last_error_value(context, cpu, 0u);
        return;
    }
    if (args[4] == 0u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }
    if ((size_t)args[5] < source_count) {
        locale_api_error(context, cpu, WIN32_ERROR_INSUFFICIENT_BUFFER);
        return;
    }
    if (!stronghold_guest_write_bytes(
            context->memory, args[4], mapped, source_count)) {
        raise_guest_access_violation(cpu);
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)source_count;
}


static bool read_guest_wide_span(
    const StrongholdWin32HleContext *context,
    uint32_t guest_va,
    int32_t count,
    bool include_nul,
    uint16_t *destination,
    size_t capacity,
    size_t *written)
{
    if (written != NULL)
        *written = 0u;
    if (context == NULL || context->memory == NULL || guest_va == 0u ||
        destination == NULL || capacity == 0u || written == NULL)
        return false;

    if (count < 0) {
        for (size_t i = 0u; i < capacity; ++i) {
            const uint64_t address = (uint64_t)guest_va + i * 2u;
            uint16_t value = 0u;
            if (address > UINT32_MAX - 1u ||
                !stronghold_guest_read16(
                    context->memory, (uint32_t)address, &value))
                return false;
            if (value == 0u) {
                if (include_nul) {
                    destination[i] = 0u;
                    *written = i + 1u;
                } else {
                    *written = i;
                }
                return true;
            }
            destination[i] = value;
        }
        return false;
    }

    if (count == 0 || (size_t)count > capacity)
        return false;
    if (!stronghold_guest_memory_contains(
            context->memory, guest_va, (size_t)count * sizeof(uint16_t)))
        return false;
    for (size_t i = 0u; i < (size_t)count; ++i) {
        if (!stronghold_guest_read16(
                context->memory, guest_va + (uint32_t)(i * 2u),
                &destination[i]))
            return false;
    }
    *written = (size_t)count;
    return true;
}

static uint16_t unicode_simple_upper(uint16_t value)
{
    if (value >= (uint16_t)'a' && value <= (uint16_t)'z')
        return (uint16_t)(value - 0x20u);
    if ((value >= 0x0430u && value <= 0x044Fu) ||
        (value >= 0x0450u && value <= 0x045Fu))
        return (uint16_t)(value - 0x20u);
    if (value == 0x0451u)
        return 0x0401u;
    if ((value >= 0x00E0u && value <= 0x00F6u) ||
        (value >= 0x00F8u && value <= 0x00FEu))
        return (uint16_t)(value - 0x20u);
    if ((value >= 0x03B1u && value <= 0x03C1u) ||
        (value >= 0x03C3u && value <= 0x03CBu))
        return (uint16_t)(value - 0x20u);
    if (value == 0x03C2u)
        return 0x03A3u;
    if (value == 0x00FFu)
        return 0x0178u;
    if (value == 0x0131u)
        return 0x0049u;
    return value;
}

static uint16_t unicode_simple_lower(uint16_t value)
{
    if (value >= (uint16_t)'A' && value <= (uint16_t)'Z')
        return (uint16_t)(value + 0x20u);
    if ((value >= 0x0410u && value <= 0x042Fu) ||
        (value >= 0x0400u && value <= 0x040Fu))
        return (uint16_t)(value + 0x20u);
    if (value == 0x0401u)
        return 0x0451u;
    if ((value >= 0x00C0u && value <= 0x00D6u) ||
        (value >= 0x00D8u && value <= 0x00DEu))
        return (uint16_t)(value + 0x20u);
    if ((value >= 0x0391u && value <= 0x03A1u) ||
        (value >= 0x03A3u && value <= 0x03ABu))
        return (uint16_t)(value + 0x20u);
    if (value == 0x0178u)
        return 0x00FFu;
    return value;
}

static uint16_t unicode_ctype1(uint16_t value)
{
    if (value == 0u || value < 0x20u ||
        (value >= 0x7Fu && value <= 0x9Fu))
        return WIN32_C1_CNTRL;

    if (value == 0x20u || value == 0x09u)
        return WIN32_C1_SPACE | WIN32_C1_BLANK;
    if (value == 0x0Au || value == 0x0Bu ||
        value == 0x0Cu || value == 0x0Du ||
        value == 0x85u || value == 0x00A0u ||
        (value >= 0x2000u && value <= 0x200Au) ||
        value == 0x2028u || value == 0x2029u ||
        value == 0x202Fu || value == 0x205Fu || value == 0x3000u)
        return WIN32_C1_SPACE;

    if ((value >= (uint16_t)'0' && value <= (uint16_t)'9') ||
        (value >= 0x0660u && value <= 0x0669u) ||
        (value >= 0x06F0u && value <= 0x06F9u) ||
        (value >= 0xFF10u && value <= 0xFF19u)) {
        uint16_t result = WIN32_C1_DIGIT;
        if ((value >= (uint16_t)'0' && value <= (uint16_t)'9'))
            result |= WIN32_C1_XDIGIT;
        return result;
    }

    if ((value >= (uint16_t)'A' && value <= (uint16_t)'Z') ||
        (value >= 0x0410u && value <= 0x042Fu) ||
        (value >= 0x0400u && value <= 0x040Fu) ||
        (value >= 0x00C0u && value <= 0x00D6u) ||
        (value >= 0x00D8u && value <= 0x00DEu) ||
        (value >= 0x0391u && value <= 0x03A1u) ||
        (value >= 0x03A3u && value <= 0x03ABu) ||
        value == 0x0178u || value == 0x0401u) {
        uint16_t result = WIN32_C1_ALPHA | WIN32_C1_UPPER;
        if ((value >= (uint16_t)'A' && value <= (uint16_t)'F'))
            result |= WIN32_C1_XDIGIT;
        return result;
    }

    if ((value >= (uint16_t)'a' && value <= (uint16_t)'z') ||
        (value >= 0x0430u && value <= 0x044Fu) ||
        (value >= 0x0450u && value <= 0x045Fu) ||
        (value >= 0x00DFu && value <= 0x00F6u) ||
        (value >= 0x00F8u && value <= 0x00FFu) ||
        (value >= 0x03B1u && value <= 0x03C1u) ||
        (value >= 0x03C3u && value <= 0x03CBu) ||
        value == 0x0131u) {
        uint16_t result = WIN32_C1_ALPHA | WIN32_C1_LOWER;
        if ((value >= (uint16_t)'a' && value <= (uint16_t)'f'))
            result |= WIN32_C1_XDIGIT;
        return result;
    }

    if ((value >= 0x21u && value <= 0x2Fu) ||
        (value >= 0x3Au && value <= 0x40u) ||
        (value >= 0x5Bu && value <= 0x60u) ||
        (value >= 0x7Bu && value <= 0x7Eu) ||
        (value >= 0x2000u && value <= 0x206Fu))
        return WIN32_C1_PUNCT;

    if (value >= 0xD800u && value <= 0xDFFFu)
        return 0u;
    return 0x0200u; /* C1_DEFINED */
}

void stronghold_win32_hle_get_locale_info_w(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[4];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 4u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 16u))
        return;

    const uint32_t lcid = args[0] == 0u ? 0x0419u : args[0];
    const uint32_t flags = args[1] & 0xA0000000u;
    const uint32_t type = args[1] & 0x00FFFFFFu;
    if (!locale_lcid_supported(lcid) ||
        (args[1] & ~(0xA0000000u | 0x00FFFFFFu)) != 0u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }

    const uint8_t *text = NULL;
    size_t text_bytes = 0u;
    uint32_t numeric = 0u;
    bool is_numeric = false;
    if (!locale_value(
            lcid, type, &text, &text_bytes, &numeric, &is_numeric)) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
        return;
    }

    if ((flags & WIN32_LOCALE_RETURN_NUMBER) != 0u) {
        if (!is_numeric) {
            locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
            return;
        }
        if (args[3] == 0u) {
            set_thread_last_error_value(context, cpu, 0u);
            cpu->gpr[STRONGHOLD_X86_EAX] = 2u;
            return;
        }
        if (args[2] == 0u) {
            locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
            return;
        }
        if (args[3] < 2u) {
            locale_api_error(context, cpu, WIN32_ERROR_INSUFFICIENT_BUFFER);
            return;
        }
        if (!stronghold_guest_write32(context->memory, args[2], numeric)) {
            raise_guest_access_violation(cpu);
            return;
        }
        set_thread_last_error_value(context, cpu, 0u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 2u;
        return;
    }

    if (text == NULL || text_bytes == 0u || text_bytes > 4096u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
        return;
    }
    const uint32_t required = (uint32_t)text_bytes;
    if (args[3] == 0u) {
        set_thread_last_error_value(context, cpu, 0u);
        cpu->gpr[STRONGHOLD_X86_EAX] = required;
        return;
    }
    if (args[2] == 0u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }
    if (args[3] < required) {
        locale_api_error(context, cpu, WIN32_ERROR_INSUFFICIENT_BUFFER);
        return;
    }
    if (!stronghold_guest_memory_contains(
            context->memory, args[2], (size_t)required * 2u)) {
        raise_guest_access_violation(cpu);
        return;
    }
    /* Locale tables are host-owned byte strings. Convert their CP1251 bytes
     * directly using the same fixed map as MultiByteToWideChar. */
    for (uint32_t i = 0u; i < required; ++i) {
        uint32_t value = 0u;
        bool mapped = false;
        if (text[i] < 0x80u) {
            value = text[i];
            mapped = true;
        } else {
            static const uint16_t cp1251_map[128] = {
                0x0402u,0x0403u,0x201Au,0x0453u,0x201Eu,0x2026u,0x2020u,0x2021u,
                0x20ACu,0x2030u,0x0409u,0x2039u,0x040Au,0x040Cu,0x040Bu,0x040Fu,
                0x0452u,0x2018u,0x2019u,0x201Cu,0x201Du,0x2022u,0x2013u,0x2014u,
                0xFFFDu,0x2122u,0x0459u,0x203Au,0x045Au,0x045Cu,0x045Bu,0x045Fu,
                0x00A0u,0x040Eu,0x045Eu,0x0408u,0x00A4u,0x0490u,0x00A6u,0x00A7u,
                0x0401u,0x00A9u,0x0404u,0x00ABu,0x00ACu,0x00ADu,0x00AEu,0x0407u,
                0x00B0u,0x00B1u,0x0406u,0x0456u,0x0491u,0x00B5u,0x00B6u,0x00B7u,
                0x0451u,0x2116u,0x0454u,0x00BBu,0x0458u,0x0405u,0x0455u,0x0457u,
                0x0410u,0x0411u,0x0412u,0x0413u,0x0414u,0x0415u,0x0416u,0x0417u,
                0x0418u,0x0419u,0x041Au,0x041Bu,0x041Cu,0x041Du,0x041Eu,0x041Fu,
                0x0420u,0x0421u,0x0422u,0x0423u,0x0424u,0x0425u,0x0426u,0x0427u,
                0x0428u,0x0429u,0x042Au,0x042Bu,0x042Cu,0x042Du,0x042Eu,0x042Fu,
                0x0430u,0x0431u,0x0432u,0x0433u,0x0434u,0x0435u,0x0436u,0x0437u,
                0x0438u,0x0439u,0x043Au,0x043Bu,0x043Cu,0x043Du,0x043Eu,0x043Fu,
                0x0440u,0x0441u,0x0442u,0x0443u,0x0444u,0x0445u,0x0446u,0x0447u,
                0x0448u,0x0449u,0x044Au,0x044Bu,0x044Cu,0x044Du,0x044Eu,0x044Fu
            };
            const uint16_t mapped_value = cp1251_map[text[i] - 0x80u];
            value = mapped_value == 0xFFFDu ? 0xFFFDu : mapped_value;
            mapped = true;
        }
        if (!mapped || !stronghold_guest_write16(
                context->memory, args[2] + i * 2u, (uint16_t)value)) {
            raise_guest_access_violation(cpu);
            return;
        }
    }

    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = required;
}

void stronghold_win32_hle_lcmap_string_w(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[6];
    uint16_t source[4096], mapped[4096];
    size_t source_count = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 6u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 24u))
        return;

    const uint32_t lcid = args[0] == 0u ? 0x0419u : args[0];
    const uint32_t flags = args[1];
    if (!locale_lcid_supported(lcid) ||
        (flags != 0u && flags != WIN32_LCMAP_LOWERCASE &&
         flags != WIN32_LCMAP_UPPERCASE)) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
        return;
    }
    if (!read_guest_wide_span(
            context, args[2], (int32_t)args[3], true,
            source, sizeof(source) / sizeof(source[0]), &source_count)) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }

    for (size_t i = 0u; i < source_count; ++i)
        mapped[i] = flags == WIN32_LCMAP_LOWERCASE
            ? unicode_simple_lower(source[i])
            : (flags == WIN32_LCMAP_UPPERCASE
                ? unicode_simple_upper(source[i]) : source[i]);

    if (args[5] == 0u) {
        set_thread_last_error_value(context, cpu, 0u);
        cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)source_count;
        return;
    }
    if (args[4] == 0u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }
    if ((size_t)args[5] < source_count) {
        locale_api_error(context, cpu, WIN32_ERROR_INSUFFICIENT_BUFFER);
        return;
    }
    if (!stronghold_guest_memory_contains(
            context->memory, args[4], source_count * sizeof(uint16_t))) {
        raise_guest_access_violation(cpu);
        return;
    }
    for (size_t i = 0u; i < source_count; ++i) {
        if (!stronghold_guest_write16(
                context->memory, args[4] + (uint32_t)(i * 2u), mapped[i])) {
            raise_guest_access_violation(cpu);
            return;
        }
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)source_count;
}

void stronghold_win32_hle_get_string_type_w(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[4];
    uint16_t source[4096];
    size_t source_count = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 4u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 16u))
        return;
    if (args[0] != WIN32_CTYPE1) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
        return;
    }
    if (!read_guest_wide_span(
            context, args[1], (int32_t)args[2], true,
            source, sizeof(source) / sizeof(source[0]), &source_count) ||
        args[3] == 0u ||
        source_count > UINT32_MAX / sizeof(uint16_t)) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }
    if (!stronghold_guest_memory_contains(
            context->memory, args[3], source_count * sizeof(uint16_t))) {
        raise_guest_access_violation(cpu);
        return;
    }
    for (size_t i = 0u; i < source_count; ++i) {
        if (!stronghold_guest_write16(
                context->memory, args[3] + (uint32_t)(i * 2u),
                unicode_ctype1(source[i]))) {
            raise_guest_access_violation(cpu);
            return;
        }
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_compare_string_w(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[6];
    uint16_t left[4096], right[4096];
    size_t left_count = 0u, right_count = 0u;
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 6u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 24u))
        return;

    const uint32_t lcid = args[0] == 0u ? 0x0419u : args[0];
    if (!locale_lcid_supported(lcid) ||
        (args[1] != 0u && args[1] != WIN32_NORM_IGNORECASE)) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_FLAGS);
        return;
    }
    if (!read_guest_wide_span(
            context, args[2], (int32_t)args[3], false,
            left, sizeof(left) / sizeof(left[0]), &left_count) ||
        !read_guest_wide_span(
            context, args[4], (int32_t)args[5], false,
            right, sizeof(right) / sizeof(right[0]), &right_count)) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }

    const size_t common = left_count < right_count
        ? left_count : right_count;
    for (size_t i = 0u; i < common; ++i) {
        const uint16_t a = (args[1] & WIN32_NORM_IGNORECASE) != 0u
            ? unicode_simple_upper(left[i]) : left[i];
        const uint16_t b = (args[1] & WIN32_NORM_IGNORECASE) != 0u
            ? unicode_simple_upper(right[i]) : right[i];
        if (a < b) {
            set_thread_last_error_value(context, cpu, 0u);
            cpu->gpr[STRONGHOLD_X86_EAX] = WIN32_CSTR_LESS_THAN;
            return;
        }
        if (a > b) {
            set_thread_last_error_value(context, cpu, 0u);
            cpu->gpr[STRONGHOLD_X86_EAX] = WIN32_CSTR_GREATER_THAN;
            return;
        }
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] =
        left_count < right_count ? WIN32_CSTR_LESS_THAN :
        (left_count > right_count ? WIN32_CSTR_GREATER_THAN :
            WIN32_CSTR_EQUAL);
}

void stronghold_win32_hle_is_debugger_present(StrongholdX86CpuState *cpu)
{
    finish_noarg_u32(cpu, 0u);
}

static void filetime_days_to_civil(
    int64_t days_since_1970,
    int64_t *year_out,
    unsigned *month_out,
    unsigned *day_out)
{
    int64_t z = days_since_1970 + INT64_C(719468);
    const int64_t era = (z >= 0 ? z : z - INT64_C(146096)) /
        INT64_C(146097);
    const unsigned day_of_era =
        (unsigned)(z - era * INT64_C(146097));
    const unsigned year_of_era =
        (day_of_era - day_of_era / 1460u +
         day_of_era / 36524u - day_of_era / 146096u) / 365u;
    int64_t year = (int64_t)year_of_era + era * 400;
    const unsigned day_of_year =
        day_of_era - (365u * year_of_era + year_of_era / 4u -
                      year_of_era / 100u);
    const unsigned month_prime = (5u * day_of_year + 2u) / 153u;
    const unsigned day =
        day_of_year - (153u * month_prime + 2u) / 5u + 1u;
    const unsigned month = month_prime < 10u
        ? month_prime + 3u : month_prime - 9u;
    year += month <= 2u ? 1 : 0;
    *year_out = year;
    *month_out = month;
    *day_out = day;
}

void stronghold_win32_hle_file_time_to_dos_date_time(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[3];
    uint64_t filetime = 0u;
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 3u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 12u))
        return;
    if (args[0] == 0u || args[1] == 0u || args[2] == 0u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }
    if (!stronghold_guest_read64(context->memory, args[0], &filetime)) {
        raise_guest_access_violation(cpu);
        return;
    }

    /* FILETIME counts 100-ns intervals since 1601-01-01 UTC. The DOS
     * structure stores whole seconds in two-second units and covers
     * 1980-01-01 through 2107-12-31. */
    const uint64_t seconds = filetime / UINT64_C(10000000);
    const uint64_t whole_days = seconds / UINT64_C(86400);
    const uint64_t seconds_today = seconds % UINT64_C(86400);
    const int64_t days_since_unix = (int64_t)whole_days -
        INT64_C(134774); /* 1601-01-01 through 1969-12-31 */
    int64_t year = 0;
    unsigned month = 0u, day = 0u;
    filetime_days_to_civil(
        days_since_unix, &year, &month, &day);
    if (year < 1980 || year > 2107 ||
        month == 0u || month > 12u || day == 0u || day > 31u) {
        locale_api_error(context, cpu, WIN32_ERROR_INVALID_PARAMETER);
        return;
    }

    const uint32_t hour = (uint32_t)(seconds_today / 3600u);
    const uint32_t minute = (uint32_t)((seconds_today / 60u) % 60u);
    const uint32_t second = (uint32_t)(seconds_today % 60u);
    const uint16_t fat_date = (uint16_t)(
        ((uint16_t)(year - 1980) << 9) |
        ((uint16_t)month << 5) |
        (uint16_t)day);
    const uint16_t fat_time = (uint16_t)(
        ((uint16_t)hour << 11) |
        ((uint16_t)minute << 5) |
        (uint16_t)(second / 2u));
    if (!stronghold_guest_write16(context->memory, args[1], fat_date) ||
        !stronghold_guest_write16(context->memory, args[2], fat_time)) {
        raise_guest_access_violation(cpu);
        return;
    }
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_get_system_time_as_file_time(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args) ||
        args[0] == 0u) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    const time_t now = time(NULL);
    if (now < (time_t)0) {
        set_thread_last_error_value(context, cpu, 1u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    const uint64_t filetime =
        ((uint64_t)now + UINT64_C(11644473600)) *
        UINT64_C(10000000);
    if (!stronghold_guest_write32(
            context->memory, args[0], (uint32_t)filetime) ||
        !stronghold_guest_write32(
            context->memory, args[0] + 4u,
            (uint32_t)(filetime >> 32))) {
        raise_guest_access_violation(cpu);
        return;
    }

    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
}

static bool invoke_guest_unhandled_exception_filter(
    StrongholdWin32HleContext *context,
    StrongholdX86CpuState *cpu,
    uint32_t exception_record_guest_va,
    uint32_t context_guest_va,
    bool *invoked,
    uint32_t *filter_result)
{
    uint32_t filter_guest_va = 0u;
    uint32_t exception_pointers_guest_va = 0u;
    bool allocated = false;
    bool ok = false;

    if (invoked != NULL)
        *invoked = false;
    if (filter_result != NULL)
        *filter_result = 0u;
    if (context == NULL || context->memory == NULL || cpu == NULL ||
        invoked == NULL || filter_result == NULL ||
        exception_record_guest_va == 0u || context_guest_va == 0u)
        return false;

    lock_metadata(&guest_tls_metadata_lock, context);
    filter_guest_va = context->unhandled_exception_filter_guest_va;
    unlock_metadata(&guest_tls_metadata_lock);
    if (filter_guest_va == 0u)
        return true;

    /* The EXCEPTION_POINTERS pair is transient guest memory, not a host
     * pointer. Use the already-attached process heap and free it after the
     * callback. If the heap is not ready, fail closed instead of fabricating
     * a stack object whose lifetime could overlap guest callback stack use. */
    lock_metadata(&guest_heap_metadata_lock, context);
    if (context->process_heap != NULL) {
        allocated = stronghold_guest_heap_alloc(
            context->process_heap, 2u * sizeof(uint32_t), 4u,
            &exception_pointers_guest_va);
    }
    unlock_metadata(&guest_heap_metadata_lock);
    if (!allocated)
        return false;

    ok = stronghold_guest_write32(
            context->memory, exception_pointers_guest_va,
            exception_record_guest_va) &&
        stronghold_guest_write32(
            context->memory, exception_pointers_guest_va + 4u,
            context_guest_va);
    if (ok) {
        *invoked = true;
        ok = stronghold_win32_seh_invoke_guest_stdcall1(
            cpu, filter_guest_va, exception_pointers_guest_va,
            filter_result) == STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK;
    }

    lock_metadata(&guest_heap_metadata_lock, context);
    const bool freed = stronghold_guest_heap_free(
        context->process_heap, exception_pointers_guest_va);
    unlock_metadata(&guest_heap_metadata_lock);
    return ok && freed;
}

static bool release_seh_frame_preserving_exception(
    StrongholdX86CpuState *cpu,
    StrongholdWin32SehExceptionFrame *frame)
{
    if (cpu == NULL || frame == NULL)
        return false;
    const uint32_t saved_exception = cpu->exception_code;
    cpu->exception_code = 0u;
    const StrongholdWin32SehFrameResult result =
        stronghold_win32_seh_release_exception_frame(cpu, frame);
    cpu->exception_code = saved_exception;
    return result == STRONGHOLD_WIN32_SEH_FRAME_OK;
}

static bool restore_exception_record_flags(
    StrongholdWin32HleContext *context,
    uint32_t exception_record_guest_va,
    uint32_t previous_flags)
{
    if (context == NULL || context->memory == NULL ||
        exception_record_guest_va == 0u)
        return false;
    return stronghold_guest_write32(
        context->memory, exception_record_guest_va + 4u, previous_flags);
}

static void seh_request_process_exit(
    StrongholdWin32HleContext *context,
    StrongholdX86CpuState *cpu,
    uint32_t status,
    uint32_t exit_code)
{
    if (context != NULL) {
        lock_metadata(&guest_tls_metadata_lock, context);
        context->process_exit_requested = true;
        context->process_exit_code = exit_code;
        unlock_metadata(&guest_tls_metadata_lock);
    }
    if (cpu != NULL)
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_PROCESS_EXIT;
    (void)status;
}

/*
 * RaiseException performs a real guest FS:[0] frame search. A translated
 * frame handler may resume only with ExceptionContinueExecution and a valid,
 * mapped x86 CONTEXT. When every frame returns ExceptionContinueSearch, the
 * installed top-level unhandled-exception filter is invoked through the same
 * guest dispatcher. Its ExceptionContinueExecution result may resume only a
 * continuable exception with a valid CONTEXT; all other dispositions fail
 * closed through the process-exit path rather than silently resuming.
 */
void stronghold_win32_hle_raise_exception(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    StrongholdWin32SehRaiseRequest request = { 0 };
    StrongholdWin32SehSearchSummary search = { 0 };

    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL ||
        cpu->memory != context->memory) {
        raise_guest_access_violation(cpu);
        return;
    }

    const StrongholdWin32SehRaiseRequestResult request_result =
        stronghold_win32_seh_build_raise_request_from_call_stack(
            cpu, &request);
    if (request_result != STRONGHOLD_WIN32_SEH_RAISE_REQUEST_OK) {
        if (cpu->exception_code == 0u)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }

    /* CONTEXT describes the caller after this stdcall API returns. The call
     * return address was byte-verified by the PE callsite decoder. */
    /* x86 stdcall removes the return address plus four DWORD arguments:
     * 4 + (4 * 4) = 20 bytes from the entry ESP. */
    if (request.frame.original_esp > UINT32_MAX - 20u ||
        !stronghold_guest_write32(
            context->memory,
            request.frame.context_guest_va +
                STRONGHOLD_WIN32_X86_CONTEXT_ESP_OFFSET,
            request.frame.original_esp + 20u)) {
        (void)release_seh_frame_preserving_exception(
            cpu, &request.frame);
        raise_guest_access_violation(cpu);
        return;
    }

    const StrongholdWin32SehSearchResult search_result =
        stronghold_win32_seh_dispatch_search(
            cpu, request.frame.exception_record_guest_va,
            request.frame.context_guest_va,
            request.frame.dispatcher_context_guest_va, &search);
    if (search_result != STRONGHOLD_WIN32_SEH_SEARCH_OK) {
        (void)release_seh_frame_preserving_exception(
            cpu, &request.frame);
        seh_request_process_exit(
            context, cpu, HLE_STATUS_INVALID_DISPOSITION,
            request.exception_code);
        return;
    }

    if (search.disposition ==
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_EXECUTION) {
        if ((request.exception_flags & HLE_EXCEPTION_NONCONTINUABLE) != 0u) {
            (void)release_seh_frame_preserving_exception(
                cpu, &request.frame);
            seh_request_process_exit(
                context, cpu, HLE_STATUS_NONCONTINUABLE_EXCEPTION,
                HLE_STATUS_NONCONTINUABLE_EXCEPTION);
            return;
        }

        if (!release_seh_frame_preserving_exception(
                cpu, &request.frame) ||
            !stronghold_win32_seh_restore_guest_context(
                cpu, request.frame.context_guest_va)) {
            seh_request_process_exit(
                context, cpu, STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION,
                STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);
            return;
        }
        cpu->exception_code = 0u;
        return;
    }

    if (search.disposition ==
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH) {
        bool filter_invoked = false;
        uint32_t filter_result = HLE_FILTER_CONTINUE_SEARCH;
        if (!invoke_guest_unhandled_exception_filter(
                context, cpu, request.frame.exception_record_guest_va,
                request.frame.context_guest_va,
                &filter_invoked, &filter_result)) {
            (void)release_seh_frame_preserving_exception(
                cpu, &request.frame);
            seh_request_process_exit(
                context, cpu, HLE_STATUS_INVALID_DISPOSITION,
                HLE_STATUS_INVALID_DISPOSITION);
            return;
        }

        if (filter_invoked &&
            filter_result == HLE_FILTER_CONTINUE_EXECUTION) {
            if ((request.exception_flags & HLE_EXCEPTION_NONCONTINUABLE) != 0u) {
                (void)release_seh_frame_preserving_exception(
                    cpu, &request.frame);
                seh_request_process_exit(
                    context, cpu, HLE_STATUS_NONCONTINUABLE_EXCEPTION,
                    HLE_STATUS_NONCONTINUABLE_EXCEPTION);
                return;
            }
            if (!release_seh_frame_preserving_exception(
                    cpu, &request.frame) ||
                !stronghold_win32_seh_restore_guest_context(
                    cpu, request.frame.context_guest_va)) {
                seh_request_process_exit(
                    context, cpu, STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION,
                    STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);
                return;
            }
            cpu->exception_code = 0u;
            return;
        }

        if (filter_invoked &&
            filter_result != HLE_FILTER_CONTINUE_SEARCH &&
            filter_result != HLE_FILTER_EXECUTE_HANDLER) {
            (void)release_seh_frame_preserving_exception(
                cpu, &request.frame);
            seh_request_process_exit(
                context, cpu, HLE_STATUS_INVALID_DISPOSITION,
                HLE_STATUS_INVALID_DISPOSITION);
            return;
        }

        (void)release_seh_frame_preserving_exception(
            cpu, &request.frame);
        seh_request_process_exit(
            context, cpu, HLE_STATUS_UNHANDLED_EXCEPTION,
            request.exception_code);
        return;
    }

    (void)release_seh_frame_preserving_exception(cpu, &request.frame);
    seh_request_process_exit(
        context, cpu, HLE_STATUS_INVALID_DISPOSITION,
        request.exception_code);
}

/*
 * RtlUnwind runs the verified frame handlers in the bounded plan order.
 * ExceptionContinueSearch is the only accepted unwind disposition; nested or
 * collided unwind must not be mistaken for a completed cleanup. The FS chain
 * and CPU continuation state are committed only after every handler succeeds.
 */
void stronghold_win32_hle_rtl_unwind(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    StrongholdWin32SehUnwindPlan plan = { 0 };
    StrongholdWin32SehExceptionFrame scratch_frame = { 0 };
    uint32_t exception_record_va = 0u;
    uint32_t exception_flags = HLE_EXCEPTION_UNWINDING;
    uint32_t previous_exception_flags = 0u;
    bool existing_exception_record_flags_changed = false;

    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL ||
        cpu->memory != context->memory) {
        raise_guest_access_violation(cpu);
        return;
    }

    const StrongholdWin32SehUnwindPlanResult plan_result =
        stronghold_win32_seh_build_unwind_plan_from_call_stack(cpu, &plan);
    if (plan_result != STRONGHOLD_WIN32_SEH_UNWIND_PLAN_OK) {
        if (cpu->exception_code == 0u)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }

    if (plan.exit_unwind != 0u)
        exception_flags |= HLE_EXCEPTION_EXIT_UNWIND;

    const StrongholdWin32SehFrameResult frame_result =
        stronghold_win32_seh_prepare_exception_frame(
            cpu, &scratch_frame, HLE_STATUS_UNWIND, exception_flags,
            0u, plan.target_ip_guest_va, 0u, NULL);
    if (frame_result != STRONGHOLD_WIN32_SEH_FRAME_OK) {
        seh_request_process_exit(
            context, cpu, STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION,
            STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);
        return;
    }

    exception_record_va = plan.exception_record_guest_va != 0u
        ? plan.exception_record_guest_va
        : scratch_frame.exception_record_guest_va;
    if (plan.exception_record_guest_va != 0u) {
        if (!stronghold_guest_read32(
                context->memory, exception_record_va + 4u,
                &previous_exception_flags)) {
            (void)release_seh_frame_preserving_exception(cpu, &scratch_frame);
            seh_request_process_exit(
                context, cpu, STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION,
                STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);
            return;
        }
        if (!stronghold_guest_write32(
                context->memory, exception_record_va + 4u,
                previous_exception_flags | exception_flags)) {
            (void)release_seh_frame_preserving_exception(cpu, &scratch_frame);
            seh_request_process_exit(
                context, cpu, STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION,
                STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);
            return;
        }
        existing_exception_record_flags_changed = true;
    }

    for (uint32_t i = 0u; i < plan.frame_count; ++i) {
        uint32_t disposition = UINT32_MAX;
        uint32_t establisher_frame_guest_va = 0u;
        if (!stronghold_win32_seh_resolve_establisher_frame(
                plan.frames[i].handler_guest_va, plan.frames[i].guest_va,
                &establisher_frame_guest_va)) {
            (void)release_seh_frame_preserving_exception(cpu, &scratch_frame);
            if (existing_exception_record_flags_changed &&
                !restore_exception_record_flags(
                    context, exception_record_va, previous_exception_flags)) {
                raise_guest_access_violation(cpu);
                return;
            }
            seh_request_process_exit(
                context, cpu, STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION,
                STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);
            return;
        }
        const StrongholdWin32SehHandlerCallResult call_result =
            stronghold_win32_seh_invoke_guest_handler(
                cpu, plan.frames[i].handler_guest_va,
                exception_record_va, establisher_frame_guest_va,
                scratch_frame.context_guest_va,
                scratch_frame.dispatcher_context_guest_va, &disposition);
        if (call_result != STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK ||
            disposition !=
                STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH) {
            (void)release_seh_frame_preserving_exception(
                cpu, &scratch_frame);
            if (existing_exception_record_flags_changed &&
                !restore_exception_record_flags(
                    context, exception_record_va, previous_exception_flags)) {
                raise_guest_access_violation(cpu);
                return;
            }
            seh_request_process_exit(
                context, cpu, HLE_STATUS_INVALID_DISPOSITION,
                HLE_STATUS_INVALID_DISPOSITION);
            return;
        }
    }

    if (!release_seh_frame_preserving_exception(cpu, &scratch_frame)) {
        if (existing_exception_record_flags_changed)
            (void)restore_exception_record_flags(
                context, exception_record_va, previous_exception_flags);
        seh_request_process_exit(
            context, cpu, STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION,
            STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);
        return;
    }

    const uint32_t new_exception_head = plan.exit_unwind != 0u
        ? STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END
        : plan.target_frame_guest_va;
    if (!stronghold_x86_fs_write32(cpu, 0u, new_exception_head)) {
        if (existing_exception_record_flags_changed)
            (void)restore_exception_record_flags(
                context, exception_record_va, previous_exception_flags);
        seh_request_process_exit(
            context, cpu, STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION,
            STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);
        return;
    }

    if (plan.exit_unwind != 0u) {
        seh_request_process_exit(
            context, cpu, STRONGHOLD_WIN32_STATUS_PROCESS_EXIT,
            plan.return_value);
        return;
    }

    cpu->gpr[STRONGHOLD_X86_ESP] = plan.target_frame_guest_va;
    cpu->eip = plan.target_ip_guest_va;
    cpu->gpr[STRONGHOLD_X86_EAX] = plan.return_value;
    cpu->exception_code = 0u;
}

void stronghold_win32_hle_set_unhandled_exception_filter(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    lock_metadata(&guest_tls_metadata_lock, context);
    const uint32_t previous = context->unhandled_exception_filter_guest_va;
    context->unhandled_exception_filter_guest_va = args[0];
    unlock_metadata(&guest_tls_metadata_lock);

    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = previous;
}

void stronghold_win32_hle_unhandled_exception_filter(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    /*
     * The filter address is retained exactly so a later SEH dispatcher can
     * invoke it through the shared guest dispatch table. Until that callback
     * path is wired, the documented safe result is EXCEPTION_CONTINUE_SEARCH.
     */
    (void)args[0];
    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_win32_hle_exit_process(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    lock_metadata(&guest_tls_metadata_lock, context);
    context->process_exit_requested = true;
    context->process_exit_code = args[0];
    unlock_metadata(&guest_tls_metadata_lock);

    cpu->exception_code = STRONGHOLD_WIN32_STATUS_PROCESS_EXIT;
}

void stronghold_win32_hle_terminate_process(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;

    /* This single-title runtime only models the current process. The
     * GetCurrentProcess pseudo-handle is the sole supported target. */
    if (args[0] != UINT32_MAX) {
        set_thread_last_error_value(context, cpu, 6u); /* ERROR_INVALID_HANDLE */
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    lock_metadata(&guest_tls_metadata_lock, context);
    context->process_exit_requested = true;
    context->process_exit_code = args[1];
    unlock_metadata(&guest_tls_metadata_lock);

    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
    cpu->exception_code = STRONGHOLD_WIN32_STATUS_PROCESS_EXIT;
}


void stronghold_win32_hle_get_version_ex_a(StrongholdX86CpuState *cpu)
{
    enum {
        OSVERSIONINFOA_BYTES = 148u,
        OSVERSIONINFOEXA_BYTES = 156u,
        OSVERSIONINFOA_CSD_OFFSET = 20u,
        OSVERSIONINFOEXA_PRODUCT_TYPE_OFFSET = 154u
    };
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    uint32_t size = 0u;
    if (args[0] == 0u ||
        !stronghold_guest_read32(context->memory, args[0], &size)) {
        set_thread_last_error_value(context, cpu, 87u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    if (size != OSVERSIONINFOA_BYTES &&
        size != OSVERSIONINFOEXA_BYTES) {
        set_thread_last_error_value(context, cpu, 122u);
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    /* Match the PC port's Win32 compatibility profile: Windows 8 / 6.2. */
    uint8_t cleared[OSVERSIONINFOEXA_BYTES - 4u] = {0};
    if (!stronghold_guest_write_bytes(
            context->memory, args[0] + 4u, cleared, size - 4u) ||
        !stronghold_guest_write32(context->memory, args[0], size) ||
        !stronghold_guest_write32(context->memory, args[0] + 4u, 6u) ||
        !stronghold_guest_write32(context->memory, args[0] + 8u, 2u) ||
        !stronghold_guest_write32(context->memory, args[0] + 12u, 9200u) ||
        !stronghold_guest_write32(context->memory, args[0] + 16u, 2u) ||
        !stronghold_guest_write8(
            context->memory, args[0] + OSVERSIONINFOA_CSD_OFFSET, 0u)) {
        raise_guest_access_violation(cpu);
        return;
    }

    if (size == OSVERSIONINFOEXA_BYTES &&
        !stronghold_guest_write8(
            context->memory,
            args[0] + OSVERSIONINFOEXA_PRODUCT_TYPE_OFFSET, 1u)) {
        raise_guest_access_violation(cpu);
        return;
    }

    set_thread_last_error_value(context, cpu, 0u);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}
void stronghold_win32_hle_get_current_process_id(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 0u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

/* Kernel32 Interlocked APIs share the same bounded guest-memory atomic
 * primitives used by pcrecomp-lifted LOCK instructions. */
static bool guest_interlocked_update(
    StrongholdWin32HleContext *context,
    uint32_t address,
    uint32_t operand,
    uint32_t operation,
    uint32_t *result)
{
    uint32_t old_value = 0u;
    bool ok = false;
    if (context == NULL || context->memory == NULL || result == NULL)
        return false;
    if (operation == 0u) {
        ok = stronghold_guest_atomic_xadd32(
            context->memory, address, 1u, &old_value);
        *result = old_value + 1u;
    } else if (operation == 1u) {
        ok = stronghold_guest_atomic_xadd32(
            context->memory, address, UINT32_MAX, &old_value);
        *result = old_value - 1u;
    } else {
        ok = stronghold_guest_atomic_xchg32(
            context->memory, address, operand, &old_value);
        *result = old_value;
    }
    return ok;
}

void stronghold_win32_hle_interlocked_increment(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1], result = 0u;
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    if (!guest_interlocked_update(context, args[0], 0u, 0u, &result)) {
        raise_guest_access_violation(cpu);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

void stronghold_win32_hle_interlocked_decrement(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1], result = 0u;
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    if (!guest_interlocked_update(context, args[0], 0u, 1u, &result)) {
        raise_guest_access_violation(cpu);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

void stronghold_win32_hle_interlocked_exchange(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2], result = 0u;
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;
    if (!guest_interlocked_update(context, args[0], args[1], 2u, &result)) {
        raise_guest_access_violation(cpu);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

static volatile uint32_t guest_cs_table_lock;

static void lock_guest_cs_table(void)
{
    while (__sync_lock_test_and_set(&guest_cs_table_lock, 1u) != 0u) {
    }
}

static void unlock_guest_cs_table(void)
{
    __sync_lock_release(&guest_cs_table_lock);
}

static StrongholdWin32HleCriticalSection *find_critical_section(
    StrongholdWin32HleContext *context,
    uint32_t guest_address,
    bool create)
{
    StrongholdWin32HleCriticalSection *empty = NULL;
    if (context == NULL)
        return NULL;
    for (size_t i = 0u; i < 64u; ++i) {
        StrongholdWin32HleCriticalSection *const slot =
            &context->critical_sections[i];
        if (slot->active && slot->guest_address == guest_address)
            return slot;
        if (!slot->active && empty == NULL)
            empty = slot;
    }
    if (!create || empty == NULL)
        return NULL;
    empty->guest_address = guest_address;
    empty->owner_thread_id = 0u;
    empty->recursion_count = 0u;
    empty->active = true;
    return empty;
}

static bool write_critical_section_state(
    StrongholdWin32HleContext *context,
    uint32_t guest_address,
    uint32_t owner_thread_id,
    uint32_t recursion_count)
{
    const uint32_t lock_count =
        recursion_count == 0u ? UINT32_MAX : recursion_count - 1u;
    return stronghold_guest_write32(context->memory, guest_address + 4u,
                                    lock_count) &&
        stronghold_guest_write32(context->memory, guest_address + 8u,
                                 recursion_count) &&
        stronghold_guest_write32(context->memory, guest_address + 12u,
                                 owner_thread_id);
}

static uint32_t count_active_critical_sections(
    const StrongholdWin32HleContext *context)
{
    uint32_t count = 0u;
    if (context == NULL)
        return 0u;
    for (size_t i = 0u; i < 64u; ++i) {
        if (context->critical_sections[i].active)
            ++count;
    }
    return count;
}

/* The CRT lowio descriptor table stores a CRITICAL_SECTION at +0x0C
 * within each 64-byte entry. During SEH cleanup, the original guest can
 * reach LeaveCriticalSection before that entry's lock was initialized or
 * entered. Only tolerate this exact table slot when its full 24-byte guest
 * structure is still zero; all other unregistered unlocks remain errors. */
static bool is_zeroed_lowio_critical_section(
    const StrongholdWin32HleContext *context,
    uint32_t guest_address)
{
    enum {
        LOWIO_DESCRIPTOR_COUNT_VA = 0x016420C8u,
        LOWIO_DESCRIPTOR_TABLE_VA = 0x016420E0u,
        LOWIO_DESCRIPTOR_GROUP_SIZE = 32u,
        LOWIO_DESCRIPTOR_ENTRY_SIZE = 64u,
        LOWIO_CRITICAL_SECTION_OFFSET = 12u,
        LOWIO_DESCRIPTOR_TABLE_CAPACITY = 64u
    };
    uint32_t descriptor_count = 0u;
    if (context == NULL || context->memory == NULL ||
        !stronghold_guest_read32(
            context->memory, LOWIO_DESCRIPTOR_COUNT_VA, &descriptor_count) ||
        descriptor_count == 0u || descriptor_count > 0x10000u)
        return false;

    const uint32_t group_count =
        (descriptor_count + LOWIO_DESCRIPTOR_GROUP_SIZE - 1u) /
        LOWIO_DESCRIPTOR_GROUP_SIZE;
    if (group_count > LOWIO_DESCRIPTOR_TABLE_CAPACITY)
        return false;

    for (uint32_t group = 0u; group < group_count; ++group) {
        uint32_t table_base = 0u;
        const uint32_t table_va =
            LOWIO_DESCRIPTOR_TABLE_VA + group * sizeof(uint32_t);
        if (!stronghold_guest_read32(
                context->memory, table_va, &table_base) ||
            table_base == 0u)
            continue;

        const uint32_t remaining =
            descriptor_count - group * LOWIO_DESCRIPTOR_GROUP_SIZE;
        const uint32_t entries =
            remaining < LOWIO_DESCRIPTOR_GROUP_SIZE
                ? remaining : LOWIO_DESCRIPTOR_GROUP_SIZE;
        for (uint32_t entry = 0u; entry < entries; ++entry) {
            const uint64_t expected =
                (uint64_t)table_base +
                (uint64_t)entry * LOWIO_DESCRIPTOR_ENTRY_SIZE +
                LOWIO_CRITICAL_SECTION_OFFSET;
            if (expected != guest_address)
                continue;

            for (uint32_t word = 0u; word < 6u; ++word) {
                uint32_t value = 0u;
                const uint64_t address =
                    expected + (uint64_t)word * sizeof(uint32_t);
                if (address > UINT32_MAX - 3u ||
                    !stronghold_guest_read32(
                        context->memory, (uint32_t)address, &value) ||
                    value != 0u)
                    return false;
            }
            return true;
        }
    }
    return false;
}

/* Failure reasons: 1=invalid context/address, 2=table capacity,
 * 3=section currently owned, 4=guest structure write failed. */
static bool initialize_guest_critical_section(
    StrongholdWin32HleContext *context,
    uint32_t address)
{
    StrongholdWin32HleCriticalSectionDiagnostics *diag =
        context != NULL ? &context->critical_section_diagnostics : NULL;
    if (diag != NULL) {
        const uint32_t init_index = diag->initialize_calls;
        ++diag->initialize_calls;
        diag->last_guest_address = address;
        diag->last_failure_reason = 0u;
        if (init_index < 32u)
            diag->initialize_guest_addresses[init_index] = address;
    }
    if (context == NULL || context->memory == NULL || address == 0u ||
        (address & 3u) != 0u ||
        (uint64_t)address + 24u > UINT64_C(0x100000000)) {
        if (diag != NULL) {
            ++diag->initialize_failures;
            diag->last_failure_reason = 1u;
        }
        return false;
    }

    lock_guest_cs_table();
    StrongholdWin32HleCriticalSection *const slot =
        find_critical_section(context, address, true);
    if (slot == NULL || slot->owner_thread_id != 0u) {
        if (diag != NULL) {
            ++diag->initialize_failures;
            diag->last_failure_reason = slot == NULL ? 2u : 3u;
            diag->active_slots = count_active_critical_sections(context);
        }
        unlock_guest_cs_table();
        return false;
    }
    slot->owner_thread_id = 0u;
    slot->recursion_count = 0u;
    const bool initialized =
        stronghold_guest_write32(context->memory, address, 0u) &&
        write_critical_section_state(context, address, 0u, 0u) &&
        stronghold_guest_write32(context->memory, address + 16u, 0u) &&
        stronghold_guest_write32(context->memory, address + 20u, 0u);
    if (!initialized) {
        slot->active = false;
        if (diag != NULL) {
            ++diag->initialize_failures;
            diag->last_failure_reason = 4u;
        }
    } else if (diag != NULL) {
        ++diag->initialize_successes;
    }
    if (diag != NULL) {
        diag->active_slots = count_active_critical_sections(context);
        if (diag->active_slots > diag->peak_active_slots)
            diag->peak_active_slots = diag->active_slots;
    }
    unlock_guest_cs_table();
    return initialized;
}

/* Prepare a CRT-reserved guest CRITICAL_SECTION before original PE code starts.
 * This intentionally shares the same registry and 24-byte guest layout as the
 * regular InitializeCriticalSection HLE entrypoint. */
bool stronghold_win32_hle_seed_critical_section(
    StrongholdWin32HleContext *context,
    uint32_t guest_address)
{
    return initialize_guest_critical_section(context, guest_address);
}

void stronghold_win32_hle_initialize_critical_section(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    if (context != NULL)
        ++context->critical_section_diagnostics.initialize_plain_calls;
    if (!initialize_guest_critical_section(context, args[0]))
        raise_guest_access_violation(cpu);
}

/* InitializeCriticalSectionAndSpinCount has the same guest structure layout.
 * The spin count is a scheduler hint; the single game-logic thread uses the
 * same host-side lock implementation, so no guest busy-spin is required. */
void stronghold_win32_hle_initialize_critical_section_and_spin_count(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;
    if (context != NULL) {
        ++context->critical_section_diagnostics.initialize_spin_count_calls;
        context->critical_section_diagnostics.last_spin_count = args[1];
    }
    const bool initialized =
        initialize_guest_critical_section(context, args[0]);
    set_thread_last_error_value(context, cpu, initialized ? 0u : 8u);
    cpu->gpr[STRONGHOLD_X86_EAX] = initialized ? 1u : 0u;
}

void stronghold_win32_hle_delete_critical_section(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    StrongholdWin32HleCriticalSectionDiagnostics *const diag =
        context != NULL ? &context->critical_section_diagnostics : NULL;
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (diag != NULL) {
        ++diag->delete_calls;
        diag->delete_last_guest_address = 0u;
        diag->delete_last_slot_found = 0u;
        diag->delete_last_owner_thread_id = 0u;
        diag->delete_last_recursion_count = 0u;
        diag->delete_last_failure_reason = 0u;
    }
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        if (diag != NULL) {
            ++diag->delete_failures;
            diag->delete_last_failure_reason = 1u;
        }
        raise_guest_access_violation(cpu);
        return;
    }
    if (diag != NULL)
        diag->delete_last_guest_address = args[0];
    if (!finish_stdcall(cpu, context, 4u)) {
        if (diag != NULL) {
            ++diag->delete_failures;
            diag->delete_last_failure_reason = 2u;
        }
        return;
    }

    lock_guest_cs_table();
    StrongholdWin32HleCriticalSection *const slot =
        find_critical_section(context, args[0], false);
    if (diag != NULL) {
        diag->delete_last_slot_found = slot != NULL ? 1u : 0u;
        diag->delete_last_owner_thread_id =
            slot != NULL ? slot->owner_thread_id : 0u;
        diag->delete_last_recursion_count =
            slot != NULL ? slot->recursion_count : 0u;
    }
    if (slot == NULL || slot->owner_thread_id != 0u) {
        if (diag != NULL) {
            ++diag->delete_failures;
            diag->delete_last_failure_reason =
                slot == NULL ? 3u : 4u;
        }
        unlock_guest_cs_table();
        raise_guest_access_violation(cpu);
        return;
    }
    slot->active = false;
    const bool cleared =
        zero_guest_range(context->memory, args[0], 24u);
    unlock_guest_cs_table();
    if (!cleared) {
        if (diag != NULL) {
            ++diag->delete_failures;
            diag->delete_last_failure_reason = 5u;
        }
        raise_guest_access_violation(cpu);
    }
}

void stronghold_win32_hle_enter_critical_section(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    const uint32_t thread_id =
        cpu->thread_id == 0u ? 1u : cpu->thread_id;

    for (;;) {
        lock_guest_cs_table();
        StrongholdWin32HleCriticalSection *const slot =
            find_critical_section(context, args[0], false);
        if (slot == NULL) {
            unlock_guest_cs_table();
            raise_guest_access_violation(cpu);
            return;
        }
        if (slot->owner_thread_id == 0u ||
            slot->owner_thread_id == thread_id) {
            if (slot->recursion_count == UINT32_MAX) {
                unlock_guest_cs_table();
                raise_guest_access_violation(cpu);
                return;
            }
            slot->owner_thread_id = thread_id;
            ++slot->recursion_count;
            const bool written = write_critical_section_state(
                context, args[0], slot->owner_thread_id,
                slot->recursion_count);
            unlock_guest_cs_table();
            if (!written)
                raise_guest_access_violation(cpu);
            return;
        }
        unlock_guest_cs_table();
        if (context->yield != NULL)
            context->yield(context->yield_user);
        else
            __sync_synchronize();
    }
}

void stronghold_win32_hle_leave_critical_section(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    StrongholdWin32HleCriticalSectionDiagnostics *const diag =
        context != NULL ? &context->critical_section_diagnostics : NULL;
    uint32_t args[1];
    if (cpu == NULL)
        return;
    if (diag != NULL) {
        ++diag->leave_calls;
        diag->leave_last_guest_address = 0u;
        diag->leave_last_thread_id = cpu->thread_id == 0u ? 1u : cpu->thread_id;
        diag->leave_last_owner_thread_id = 0u;
        diag->leave_last_recursion_count = 0u;
        diag->leave_last_slot_found = 0u;
        diag->leave_last_failure_reason = 0u;
    }
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        if (diag != NULL) {
            ++diag->leave_failures;
            diag->leave_last_failure_reason = 4u; /* invalid context/args */
        }
        raise_guest_access_violation(cpu);
        return;
    }
    if (diag != NULL) {
        diag->leave_last_guest_address = args[0];
        diag->leave_last_memory_read_mask = 0u;
        for (uint32_t word = 0u; word < 6u; ++word) {
            uint32_t value = 0u;
            const uint64_t address =
                (uint64_t)args[0] + (uint64_t)word * sizeof(uint32_t);
            diag->leave_last_memory_words[word] = 0u;
            if (address <= UINT32_MAX - 3u &&
                stronghold_guest_read32(
                    context->memory, (uint32_t)address, &value)) {
                diag->leave_last_memory_words[word] = value;
                diag->leave_last_memory_read_mask |= UINT32_C(1) << word;
            }
        }
    }
    if (!finish_stdcall(cpu, context, 4u)) {
        if (diag != NULL) {
            ++diag->leave_failures;
            diag->leave_last_failure_reason = 5u; /* stdcall frame invalid */
        }
        return;
    }
    const uint32_t thread_id =
        cpu->thread_id == 0u ? 1u : cpu->thread_id;

    lock_guest_cs_table();
    StrongholdWin32HleCriticalSection *const slot =
        find_critical_section(context, args[0], false);
    if (diag != NULL) {
        diag->leave_last_slot_found = slot != NULL ? 1u : 0u;
        diag->leave_last_owner_thread_id =
            slot != NULL ? slot->owner_thread_id : 0u;
        diag->leave_last_recursion_count =
            slot != NULL ? slot->recursion_count : 0u;
    }
    if (slot == NULL &&
        is_zeroed_lowio_critical_section(context, args[0])) {
        if (diag != NULL) {
            ++diag->leave_uninitialized_lowio_ignored;
            diag->leave_last_failure_reason = 7u;
        }
        unlock_guest_cs_table();
        return;
    }
    if (slot == NULL || slot->owner_thread_id != thread_id ||
        slot->recursion_count == 0u) {
        if (diag != NULL) {
            ++diag->leave_failures;
            diag->leave_last_failure_reason = slot == NULL ? 1u :
                (slot->owner_thread_id != thread_id ? 2u : 3u);
        }
        unlock_guest_cs_table();
        raise_guest_access_violation(cpu);
        return;
    }
    --slot->recursion_count;
    if (slot->recursion_count == 0u)
        slot->owner_thread_id = 0u;
    const bool written = write_critical_section_state(
        context, args[0], slot->owner_thread_id, slot->recursion_count);
    unlock_guest_cs_table();
    if (!written) {
        if (diag != NULL) {
            ++diag->leave_failures;
            diag->leave_last_failure_reason = 6u; /* guest structure write */
        }
        raise_guest_access_violation(cpu);
    }
}


/* ------------------------------------------------------------------------- */
/* Offline-only Winsock / DirectPlay compatibility.                          */
/*                                                                           */
/* Stronghold's startup network probe explicitly skips hostname discovery   */
/* when WSAStartup fails, and its DirectPlay callers tolerate unavailable   */
/* providers / a null interface. These adapters report that networking is  */
/* unavailable; they never manufacture a successful socket or COM object.  */
/* ------------------------------------------------------------------------- */

#define STRONGHOLD_WSA_SYS_NOT_READY UINT32_C(10091)
#define STRONGHOLD_REGDB_E_CLASSNOTREG UINT32_C(0x80040154)
#define STRONGHOLD_CLASS_E_NOAGGREGATION UINT32_C(0x80040110)
#define STRONGHOLD_E_POINTER UINT32_C(0x80004003)
#define STRONGHOLD_E_INVALIDARG UINT32_C(0x80070057)
#define STRONGHOLD_DPERR_UNAVAILABLE UINT32_C(0x887700FA)
#define STRONGHOLD_SOCKET_ERROR UINT32_C(0xFFFFFFFF)

static void finish_offline_network_stdcall(
    StrongholdX86CpuState *cpu,
    StrongholdWin32HleContext *context,
    uint16_t argument_bytes,
    uint32_t result)
{
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
    (void)finish_stdcall(cpu, context, argument_bytes);
}

void stronghold_win32_hle_co_initialize(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    uint32_t result = 0u; /* S_OK */

    if (!read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (args[0] != 0u) {
        result = STRONGHOLD_E_INVALIDARG;
    } else if (context->com_init_count != 0u) {
        if (context->com_init_count != UINT32_MAX)
            ++context->com_init_count;
        result = 1u; /* S_FALSE: already initialized on this thread. */
    } else {
        context->com_init_count = 1u;
    }
    finish_offline_network_stdcall(cpu, context, 4u, result);
}

void stronghold_win32_hle_co_create_instance(StrongholdX86CpuState *cpu)
{
    static const uint8_t clsid_directplay[16] = {
        0x20u, 0x6Du, 0xEBu, 0xD1u, 0x23u, 0x89u, 0xD0u, 0x11u,
        0x9Du, 0x97u, 0x00u, 0xA0u, 0xC9u, 0x0Au, 0x43u, 0xCBu
    };
    static const uint8_t iid_directplay4a[16] = {
        0x31u, 0xC5u, 0xB1u, 0x0Au, 0x45u, 0x47u, 0xD1u, 0x11u,
        0xA7u, 0xA1u, 0x00u, 0x00u, 0xF8u, 0x03u, 0xABu, 0xFCu
    };
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[5];
    uint8_t clsid[16];
    uint8_t iid[16];
    uint32_t result = STRONGHOLD_REGDB_E_CLASSNOTREG;

    if (!read_stdcall_args(cpu, context, 5u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (args[4] == 0u) {
        result = STRONGHOLD_E_POINTER;
    } else if (!stronghold_guest_write32(context->memory, args[4], 0u)) {
        raise_guest_access_violation(cpu);
        return;
    } else if (args[1] != 0u) {
        result = STRONGHOLD_CLASS_E_NOAGGREGATION;
    } else if (args[0] == 0u || args[3] == 0u) {
        result = STRONGHOLD_E_POINTER;
    } else if (!stronghold_guest_read_bytes(
                   context->memory, args[0], clsid, sizeof(clsid)) ||
               !stronghold_guest_read_bytes(
                   context->memory, args[3], iid, sizeof(iid))) {
        raise_guest_access_violation(cpu);
        return;
    } else if (memcmp(clsid, clsid_directplay, sizeof(clsid)) == 0 &&
               memcmp(iid, iid_directplay4a, sizeof(iid)) == 0) {
        /* DirectPlay is intentionally unavailable in this offline build. */
        result = STRONGHOLD_REGDB_E_CLASSNOTREG;
    }
    finish_offline_network_stdcall(cpu, context, 20u, result);
}

void stronghold_win32_hle_wsa_startup(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (!read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    (void)args;
    /* No socket stack is present. Nonzero makes the game's network probe
     * skip gethostname/gethostbyname rather than fabricating a local address. */
    finish_offline_network_stdcall(
        cpu, context, 8u, STRONGHOLD_WSA_SYS_NOT_READY);
}

void stronghold_win32_hle_gethostname(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    if (!read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    (void)args;
    finish_offline_network_stdcall(
        cpu, context, 8u, STRONGHOLD_SOCKET_ERROR);
}

void stronghold_win32_hle_gethostbyname(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    if (!read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    (void)args;
    finish_offline_network_stdcall(cpu, context, 4u, 0u);
}

void stronghold_win32_hle_wsa_cleanup(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    if (!read_stdcall_args(cpu, context, 0u, NULL)) {
        raise_guest_access_violation(cpu);
        return;
    }
    finish_offline_network_stdcall(
        cpu, context, 0u, STRONGHOLD_SOCKET_ERROR);
}

void stronghold_win32_hle_direct_play_create(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[3];
    if (!read_stdcall_args(cpu, context, 3u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (args[1] == 0u) {
        finish_offline_network_stdcall(
            cpu, context, 12u, STRONGHOLD_E_INVALIDARG);
        return;
    }
    if (!stronghold_guest_write32(context->memory, args[1], 0u)) {
        raise_guest_access_violation(cpu);
        return;
    }
    /* The requested provider is not available on this offline target. */
    finish_offline_network_stdcall(
        cpu, context, 12u, STRONGHOLD_DPERR_UNAVAILABLE);
}


/* ------------------------------------------------------------------------- */
/* Miles Sound System: explicit no-audio compatibility mode.                */
/*                                                                           */
/* The PE32 audio initializer treats a nonzero AIL_waveOutOpen result as an  */
/* unavailable audio device, stores audio_enabled=0, and returns a valid     */
/* manager object. The sample and stream managers check that flag before    */
/* invoking their AIL operations. This adapter selects that observed branch */
/* and returns null/failed handles for any defensive calls that still occur. */
/* It does not decode media or pretend that sound is playing.                */
/* ------------------------------------------------------------------------- */

static void finish_offline_audio_stdcall(
    StrongholdX86CpuState *cpu,
    uint16_t argument_bytes,
    uint32_t result)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[7];
    const uint32_t argument_count = (uint32_t)argument_bytes / 4u;
    if (!read_stdcall_args(
            cpu, context, argument_count,
            argument_count == 0u ? NULL : args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    finish_offline_network_stdcall(cpu, context, argument_bytes, result);
}

void stronghold_mss32_hle_wave_out_open(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[4];
    if (!read_stdcall_args(cpu, context, 4u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    /* AIL_waveOutOpen(HDIGDRIVER *driver, HWAVEOUT *wave, device, WAVEFORMATEX*).
     * Clear both optional outputs and return MMSYSERR_ERROR so the original
     * game sets its audio-enabled flag to zero. */
    if (args[0] != 0u &&
        !stronghold_guest_write32(context->memory, args[0], 0u)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (args[1] != 0u &&
        !stronghold_guest_write32(context->memory, args[1], 0u)) {
        raise_guest_access_violation(cpu);
        return;
    }
    finish_offline_network_stdcall(cpu, context, 16u, 1u);
}

#define STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(function_name, argument_bytes, result_value) \
    void function_name(StrongholdX86CpuState *cpu)                              \
    {                                                                            \
        finish_offline_audio_stdcall(cpu, argument_bytes, result_value);        \
    }

STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_close_stream, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_set_redist_directory, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_startup, 0u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_allocate_sample_handle, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_minimum_sample_buffer_size, 12u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_mem_alloc_lock, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_init_sample, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_set_sample_type, 12u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_stream_status, 4u, UINT32_C(0xFFFFFFFF))
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_set_sample_playback_rate, 8u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_open_stream, 12u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_set_stream_loop_count, 8u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_start_stream, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_sample_buffer_ready, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_load_sample_buffer, 16u, UINT32_C(0xFFFFFFFF))
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_release_sample_handle, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_mem_free_lock, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_close_digital_driver, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_shutdown, 0u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_resume_sample, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_pause_stream, 8u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_stop_sample, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_set_named_sample_file, 20u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_start_sample, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_set_sample_pan, 8u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_set_sample_loop_count, 8u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_file_read, 8u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_file_size, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_set_sample_volume, 8u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_set_stream_volume, 8u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_sample_status, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_end_sample, 4u, 0u)
STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE(stronghold_mss32_hle_set_sample_adpcm_block_size, 8u, 0u)

#undef STRONGHOLD_DEFINE_MSS32_OFFLINE_HLE


/* ------------------------------------------------------------------------- */
/* Bink: explicit no-video mode for the incomplete source asset package.    */
/*                                                                           */
/* Static caller evidence: BinkOpen's returned handle is stored in the game */
/* object; the frame loop checks it for NULL before BinkWait/DoFrame/Next/   */
/* CopyToBuffer, and cleanup checks before BinkClose. One BinkSetVolume call */
/* occurs immediately after BinkOpen and before that playback null-check,   */
/* so its null-handle case is handled explicitly here.                      */
/*                                                                           */
/* This adapter never fabricates a BINK handle or decoded frame. If any     */
/* frame/close/pause API receives a non-NULL handle, it faults closed rather */
/* than pretending to support a decoder.                                     */
/* ------------------------------------------------------------------------- */

static void finish_offline_bink_stdcall(
    StrongholdX86CpuState *cpu,
    uint16_t argument_bytes,
    uint32_t result,
    bool require_null_handle)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[7];
    const uint32_t argument_count = (uint32_t)argument_bytes / 4u;
    if (!read_stdcall_args(
            cpu, context, argument_count,
            argument_count == 0u ? NULL : args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (require_null_handle && argument_count != 0u && args[0] != 0u) {
        raise_guest_access_violation(cpu);
        return;
    }
    finish_offline_network_stdcall(cpu, context, argument_bytes, result);
}

#define STRONGHOLD_DEFINE_BINK_NO_VIDEO_HLE(function_name, argument_bytes, result_value) \
    void function_name(StrongholdX86CpuState *cpu)                                  \
    {                                                                                \
        finish_offline_bink_stdcall(                                                 \
            cpu, argument_bytes, result_value, true);                               \
    }

void stronghold_bink_hle_open_miles(StrongholdX86CpuState *cpu)
{
    /* BinkOpenMiles callback: no audio driver is available. */
    finish_offline_bink_stdcall(cpu, 4u, 0u, false);
}

void stronghold_bink_hle_set_sound_system(StrongholdX86CpuState *cpu)
{
    /* S32 BinkSetSoundSystem(callback, parameter): zero means failure. */
    finish_offline_bink_stdcall(cpu, 8u, 0u, false);
}

STRONGHOLD_DEFINE_BINK_NO_VIDEO_HLE(stronghold_bink_hle_close, 4u, 0u)
void stronghold_bink_hle_open(StrongholdX86CpuState *cpu)
{
    /* HBINK BinkOpen(name, flags): NULL skips playback when the BIK is absent. */
    finish_offline_bink_stdcall(cpu, 8u, 0u, false);
}
STRONGHOLD_DEFINE_BINK_NO_VIDEO_HLE(stronghold_bink_hle_set_volume, 12u, 0u)
STRONGHOLD_DEFINE_BINK_NO_VIDEO_HLE(
    stronghold_bink_hle_do_frame, 4u, UINT32_C(0xFFFFFFFF))
STRONGHOLD_DEFINE_BINK_NO_VIDEO_HLE(
    stronghold_bink_hle_pause, 8u, UINT32_C(0xFFFFFFFF))
void stronghold_bink_hle_dd_surface_type(StrongholdX86CpuState *cpu)
{
    /* Bink-specific DirectDraw surface negotiation is not used for decoding. */
    finish_offline_bink_stdcall(cpu, 4u, 0u, false);
}
STRONGHOLD_DEFINE_BINK_NO_VIDEO_HLE(
    stronghold_bink_hle_copy_to_buffer, 28u, UINT32_C(0xFFFFFFFF))
STRONGHOLD_DEFINE_BINK_NO_VIDEO_HLE(stronghold_bink_hle_next_frame, 4u, 0u)
STRONGHOLD_DEFINE_BINK_NO_VIDEO_HLE(stronghold_bink_hle_wait, 4u, 1u)

#undef STRONGHOLD_DEFINE_BINK_NO_VIDEO_HLE


/* ------------------------------------------------------------------------- */
/* Explicit offline-only Win32 optional-service adapters.                    */
/*                                                                           */
/* The original PE uses Common Dialog only for user-selected file paths,     */
/* checks a GameSpy Arcade registry key, calls ShellExecute for an external  */
/* helper/error path, and balances COM with CoUninitialize. These adapters   */
/* report cancellation/unavailable services instead of fabricating UI,      */
/* registry values, or a launched process.                                   */
/* ------------------------------------------------------------------------- */

void stronghold_comdlg_hle_get_open_file_name_a(StrongholdX86CpuState *cpu)
{
    /* FALSE is the documented user-cancel/no-dialog result. */
    finish_offline_audio_stdcall(cpu, 4u, 0u);
}

void stronghold_comdlg_hle_get_save_file_name_a(StrongholdX86CpuState *cpu)
{
    finish_offline_audio_stdcall(cpu, 4u, 0u);
}

void stronghold_advapi_hle_reg_open_key_ex_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[5];
    if (!read_stdcall_args(cpu, context, 5u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    /* The observed lookup is HKCU\\Software\\GameSpy\\GameSpy Arcade.
     * It is optional; report ERROR_FILE_NOT_FOUND and clear the output key. */
    if (args[4] != 0u &&
        !stronghold_guest_write32(context->memory, args[4], 0u)) {
        raise_guest_access_violation(cpu);
        return;
    }
    finish_offline_network_stdcall(cpu, context, 20u, 2u);
}

void stronghold_advapi_hle_reg_query_value_ex_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[6];
    if (!read_stdcall_args(cpu, context, 6u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    /* No registry key/value is synthesized. Clear optional metadata outputs. */
    if (args[3] != 0u &&
        !stronghold_guest_write32(context->memory, args[3], 0u)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (args[5] != 0u &&
        !stronghold_guest_write32(context->memory, args[5], 0u)) {
        raise_guest_access_violation(cpu);
        return;
    }
    finish_offline_network_stdcall(cpu, context, 24u, 2u);
}

void stronghold_advapi_hle_reg_close_key(StrongholdX86CpuState *cpu)
{
    finish_offline_audio_stdcall(cpu, 4u, 6u); /* ERROR_INVALID_HANDLE */
}

void stronghold_shell_hle_execute_a(StrongholdX86CpuState *cpu)
{
    /* HINSTANCE <= 32 is ShellExecute failure; SE_ERR_FNF is 2. */
    finish_offline_audio_stdcall(cpu, 24u, 2u);
}

void stronghold_ole_hle_co_uninitialize(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    /* Balance the per-thread count maintained by CoInitialize. */
    if (context->com_init_count != 0u)
        --context->com_init_count;
    finish_offline_network_stdcall(cpu, context, 0u, 0u);
}


void stronghold_shfolder_hle_get_path_a(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[5];
    uint32_t hresult = UINT32_C(0x80004005); /* E_FAIL */
    static const char personal_path[] = "Game:\\userdata";

    if (!read_stdcall_args(cpu, context, 5u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }

    /* The only observed caller requests CSIDL_PERSONAL | FLAG_CREATE. Map
     * that to title-local storage: Game: follows the installed HDD/USB title
     * mount on Freeboot. Never claim a profile path or content container. */
    if (args[0] != 0u || args[1] != UINT32_C(0x8005) ||
        args[2] != 0u || args[3] != 0u || args[4] == 0u) {
        hresult = UINT32_C(0x80070057); /* E_INVALIDARG */
    } else {
        bool directory_ready = false;
        if (context->path_exists != NULL) {
            directory_ready = context->path_exists(
                context->path_exists_user, personal_path, true);
        }
        if (!directory_ready && context->create_directory != NULL) {
            uint32_t last_error = 0u;
            directory_ready = context->create_directory(
                context->create_directory_user, personal_path, &last_error);
            if (!directory_ready && context->path_exists != NULL) {
                directory_ready = context->path_exists(
                    context->path_exists_user, personal_path, true);
            }
            if (!directory_ready && last_error != 0u)
                hresult = UINT32_C(0x80070000) | (last_error & 0xFFFFu);
        }
        if (directory_ready) {
            if (!stronghold_guest_write_bytes(
                    context->memory, args[4],
                    (const uint8_t *)personal_path,
                    sizeof(personal_path))) {
                raise_guest_access_violation(cpu);
                return;
            }
            hresult = 0u; /* S_OK */
        }
    }

    finish_offline_network_stdcall(cpu, context, 20u, hresult);
}
