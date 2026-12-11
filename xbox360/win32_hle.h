#ifndef STRONGHOLD_WIN32_HLE_H
#define STRONGHOLD_WIN32_HLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "guest_memory.h"
#include "guest_module_registry.h"
#include "guest_heap.h"
#include "recomp_cpu.h"

#define STRONGHOLD_WIN32_HLE_MODULE_KERNEL32 UINT32_C(0xE4000000)
#define STRONGHOLD_WIN32_HLE_MODULE_USER32   UINT32_C(0xE4000004)
#define STRONGHOLD_WIN32_HLE_MODULE_WINMM    UINT32_C(0xE4000008)
#define STRONGHOLD_WIN32_HLE_MODULE_DDRAW    UINT32_C(0xE400000C)
#define STRONGHOLD_WIN32_HLE_MODULE_GDI32    UINT32_C(0xE4000010)
#define STRONGHOLD_WIN32_HLE_MODULE_NTDLL    UINT32_C(0xE4000014)

enum {
    STRONGHOLD_WINMM_MAX_TIMERS = 8,
    STRONGHOLD_WINMM_MAX_PERIOD_MS = 1000,
    STRONGHOLD_WIN32_HLE_MAX_PRIVATE_HEAPS = 4,
    STRONGHOLD_WIN32_HLE_PRIVATE_HEAP_BLOCKS = 512,
    STRONGHOLD_WIN32_HLE_STANDARD_HANDLE_COUNT = 3,
    STRONGHOLD_WIN32_HLE_MAX_MODULE_PATH = 260,
    STRONGHOLD_WIN32_HLE_BUILTIN_MODULE_COUNT = 6,
    STRONGHOLD_WIN32_HLE_MAX_FILE_HANDLES = 64,
    STRONGHOLD_WIN32_HLE_MAX_FIND_HANDLES = 32,
    STRONGHOLD_WIN32_HLE_MAX_FILE_PATH = 512,
    STRONGHOLD_WIN32_HLE_MAX_FILE_TRANSFER = 8 * 1024 * 1024,
    STRONGHOLD_WIN32_HLE_MAX_MUTEX_HANDLES = 16,
    STRONGHOLD_WIN32_HLE_MAX_MUTEX_NAME = 128,
    STRONGHOLD_WIN32_USER32_MAX_CLASSES = 16,
    STRONGHOLD_WIN32_USER32_MAX_WINDOWS = 32,
    STRONGHOLD_WIN32_USER32_MAX_MESSAGES = 128,
    STRONGHOLD_WIN32_USER32_MAX_CLASS_NAME = 64,
    STRONGHOLD_WIN32_USER32_MAX_WINDOW_TEXT = 128
};

typedef struct {
    StrongholdGuestHeap heap;
    StrongholdGuestHeapBlock blocks[STRONGHOLD_WIN32_HLE_PRIVATE_HEAP_BLOCKS];
    uint32_t handle;
    uint32_t arena_address;
    uint32_t arena_size;
    bool active;
} StrongholdWin32HlePrivateHeap;

enum {
    STRONGHOLD_WIN32_HLE_TLS_SLOTS = 64,
    STRONGHOLD_WIN32_HLE_TLS_THREADS = 16
};

typedef struct {
    uint32_t thread_id;
    uint32_t last_error;
    uint32_t values[STRONGHOLD_WIN32_HLE_TLS_SLOTS];
    uint32_t fls_values[STRONGHOLD_WIN32_HLE_TLS_SLOTS];
    bool active;
} StrongholdWin32HleTlsThread;

typedef struct {
    uint32_t guest_address;
    uint32_t owner_thread_id;
    uint32_t recursion_count;
    bool active;
} StrongholdWin32HleCriticalSection;

typedef bool (*StrongholdWin32HleCloseHandle)(void *user,
                                                       uint32_t handle,
                                                       uint32_t *last_error);
typedef bool (*StrongholdWin32HleSetStdHandle)(void *user,
                                               uint32_t std_handle,
                                               uint32_t handle,
                                               uint32_t *last_error);
typedef bool (*StrongholdWin32HleMessageBoxA)(
    void *user, uint32_t hwnd, const char *text,
    const char *caption, uint32_t type, uint32_t *result,
    uint32_t *last_error);
typedef bool (*StrongholdWin32HleOpenFile)(
    void *user, const char *path, uint32_t desired_access,
    uint32_t share_mode, uint32_t creation_disposition,
    uint32_t flags_attributes, uint32_t *backend_handle,
    uint64_t *file_size, uint32_t *last_error);
typedef bool (*StrongholdWin32HleReadFile)(
    void *user, uint32_t backend_handle, uint64_t offset,
    void *destination, size_t requested, size_t *bytes_read,
    uint32_t *last_error);
typedef bool (*StrongholdWin32HleWriteFile)(
    void *user, uint32_t backend_handle, uint64_t offset,
    const void *source, size_t requested, size_t *bytes_written,
    uint32_t *last_error);
typedef bool (*StrongholdWin32HleSetFileSize)(
    void *user, uint32_t backend_handle, uint64_t new_size,
    uint32_t *last_error);
typedef bool (*StrongholdWin32HleFlushFile)(
    void *user, uint32_t backend_handle, uint32_t *last_error);
typedef bool (*StrongholdWin32HleCloseFile)(
    void *user, uint32_t backend_handle, uint32_t *last_error);
typedef bool (*StrongholdWin32HleWriteConsole)(
    void *user, uint32_t console_handle, const void *source,
    size_t requested, size_t *characters_written, uint32_t *last_error);
typedef bool (*StrongholdWin32HlePathExists)(
    void *user, const char *path, bool directory);
typedef bool (*StrongholdWin32HleCreateDirectory)(
    void *user, const char *path, uint32_t *last_error);

typedef struct {
    uint32_t guest_handle;
    uint32_t backend_handle;
    uint64_t size;
    uint64_t position;
    bool writable;
    bool active;
} StrongholdWin32HleFileHandle;

typedef struct StrongholdWin32HleFindData {
    uint32_t file_attributes;
    uint64_t creation_time;
    uint64_t last_access_time;
    uint64_t last_write_time;
    uint64_t file_size;
    char file_name[260];
} StrongholdWin32HleFindData;

typedef struct {
    uint32_t guest_handle;
    uint32_t backend_handle;
    bool active;
} StrongholdWin32HleFindHandle;

typedef bool (*StrongholdWin32HleFindFirst)(
    void *user, const char *path_pattern, uint32_t *backend_handle,
    StrongholdWin32HleFindData *data, uint32_t *last_error);
typedef bool (*StrongholdWin32HleFindNext)(
    void *user, uint32_t backend_handle,
    StrongholdWin32HleFindData *data, uint32_t *last_error);
typedef bool (*StrongholdWin32HleFindClose)(
    void *user, uint32_t backend_handle, uint32_t *last_error);

typedef struct {
    uint32_t guest_handle;
    char name[STRONGHOLD_WIN32_HLE_MAX_MUTEX_NAME];
    bool named;
    bool active;
} StrongholdWin32HleMutexHandle;
typedef struct {
    uint32_t atom;
    uint32_t wndproc;
    char name[STRONGHOLD_WIN32_USER32_MAX_CLASS_NAME];
    bool active;
} StrongholdWin32User32Class;

typedef struct {
    uint32_t hwnd;
    uint32_t wndproc;
    uint32_t class_atom;
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
    bool visible;
    bool active;
    char title[STRONGHOLD_WIN32_USER32_MAX_WINDOW_TEXT];
} StrongholdWin32User32Window;

typedef struct {
    uint32_t hwnd;
    uint32_t message;
    uint32_t wparam;
    uint32_t lparam;
    uint32_t time;
    int32_t x;
    int32_t y;
    bool valid;
} StrongholdWin32User32Message;

typedef void (*StrongholdWin32HleYield)(void *user);
typedef bool (*StrongholdWin32HleDelayMs)(void *user, uint32_t milliseconds);
typedef bool (*StrongholdWin32HleClockRead)(void *user, uint64_t *now_us);
typedef bool (*StrongholdWin32HleInvokeGuestTimer)(
    void *user, uint32_t callback_va, const uint32_t args[5]);

typedef struct {
    uint32_t id;
    uint32_t callback_va;
    uint32_t user;
    uint32_t delay_ms;
    uint32_t resolution_ms;
    uint32_t event_flags;
    uint64_t next_due_us;
    bool active;
} StrongholdWin32HleTimer;

enum {
    STRONGHOLD_WIN32_HEAP_DIAG_OK = 0u,
    STRONGHOLD_WIN32_HEAP_DIAG_NO_PROCESS_HEAP = 1u,
    STRONGHOLD_WIN32_HEAP_DIAG_INVALID_FLAGS = 2u,
    STRONGHOLD_WIN32_HEAP_DIAG_MAXIMUM_BELOW_INITIAL = 3u,
    STRONGHOLD_WIN32_HEAP_DIAG_INVALID_SIZE = 4u,
    STRONGHOLD_WIN32_HEAP_DIAG_PROCESS_HEAP_EXHAUSTED = 5u,
    STRONGHOLD_WIN32_HEAP_DIAG_PRIVATE_HEAP_INIT_FAILED = 6u,
    STRONGHOLD_WIN32_HEAP_DIAG_NO_PRIVATE_SLOT = 7u,
    STRONGHOLD_WIN32_HEAP_DIAG_INVALID_HANDLE = 8u,
    STRONGHOLD_WIN32_HEAP_DIAG_ALLOCATION_FAILED = 9u,
    STRONGHOLD_WIN32_HEAP_DIAG_ZERO_FAILED = 10u
};

typedef struct {
    uint32_t create_flags;
    uint32_t create_initial_size;
    uint32_t create_maximum_size;
    uint32_t create_result;
    uint32_t create_failure;
    uint32_t create_private_heap_count;
    uint32_t create_process_heap_handle;
    uint32_t create_process_heap_base;
    uint32_t create_process_heap_size;
    uint32_t create_process_heap_blocks;
    uint32_t create_process_heap_capacity;

    uint32_t alloc_heap_handle;
    uint32_t alloc_flags;
    uint32_t alloc_size;
    uint32_t alloc_result;
    uint32_t alloc_failure;
    uint32_t alloc_heap_base;
    uint32_t alloc_heap_size;
    uint32_t alloc_heap_blocks;
    uint32_t alloc_heap_capacity;
} StrongholdWin32HleHeapDiagnostics;

typedef struct {
    uint32_t alloc_calls;
    uint32_t alloc_last_result;
    uint32_t alloc_entry_eip;
    uint32_t alloc_entry_esp;
    uint32_t alloc_return_address;
    uint32_t get_calls;
    uint32_t get_last_index;
    uint32_t get_last_value;
    uint32_t get_last_valid;
    uint32_t get_last_error;
    uint32_t set_calls;
    uint32_t set_last_index;
    uint32_t set_last_value;
    uint32_t set_last_result;
} StrongholdWin32HleTlsDiagnostics;

typedef struct {
    uint32_t alloc_calls;
    uint32_t alloc_last_callback;
    uint32_t alloc_last_result;
    uint32_t free_calls;
    uint32_t free_last_index;
    uint32_t free_last_result;
    uint32_t get_calls;
    uint32_t set_calls;
} StrongholdWin32HleFlsDiagnostics;

typedef struct {
    uint32_t calls;
    uint32_t module_handle;
    uint32_t by_ordinal;
    uint32_t ordinal;
    uint32_t result;
    char symbol[64];
    uint32_t entry_esp;
    uint32_t return_address;
    uint32_t raw_module_argument;
    uint32_t raw_symbol_argument;
    uint32_t failure_stage;
    uint32_t initialize_critical_section_and_spin_count_calls;
    uint32_t initialize_critical_section_and_spin_count_found;
    uint32_t fls_alloc_lookup_calls;
    uint32_t fls_alloc_lookup_found;
    uint32_t fls_alloc_lookup_result;
} StrongholdWin32HleProcAddressDiagnostics;

typedef struct {
    uint32_t initialize_calls;
    uint32_t initialize_successes;
    uint32_t initialize_failures;
    uint32_t initialize_plain_calls;
    uint32_t initialize_spin_count_calls;
    uint32_t last_guest_address;
    uint32_t last_spin_count;
    uint32_t last_failure_reason;
    uint32_t active_slots;
    uint32_t peak_active_slots;
    uint32_t leave_calls;
    uint32_t leave_failures;
    uint32_t leave_last_guest_address;
    uint32_t leave_last_thread_id;
    uint32_t leave_last_owner_thread_id;
    uint32_t leave_last_recursion_count;
    uint32_t leave_last_slot_found;
    uint32_t leave_last_failure_reason;
    uint32_t initialize_guest_addresses[32];
    uint32_t delete_calls;
    uint32_t delete_failures;
    uint32_t delete_last_guest_address;
    uint32_t delete_last_slot_found;
    uint32_t delete_last_owner_thread_id;
    uint32_t delete_last_recursion_count;
    uint32_t delete_last_failure_reason;
    uint32_t leave_last_memory_read_mask;
    uint32_t leave_last_memory_words[6];
    uint32_t leave_uninitialized_lowio_ignored;
} StrongholdWin32HleCriticalSectionDiagnostics;

typedef struct StrongholdWin32HleContext {
    StrongholdGuestMemory *memory;
    StrongholdGuestModuleRegistry *module_registry;
    uint32_t last_error;
    uint32_t com_init_count;
    uint32_t main_module_base;
    uint32_t builtin_module_refcounts[STRONGHOLD_WIN32_HLE_BUILTIN_MODULE_COUNT];
    uint32_t builtin_module_guest_bases[STRONGHOLD_WIN32_HLE_BUILTIN_MODULE_COUNT];
    uint32_t command_line_guest_va;
    uint32_t environment_guest_va;
    uint32_t environment_size;
    uint32_t environment_w_guest_va;
    uint32_t environment_w_size;
    uint32_t environment_w_refcount;
    uint32_t unhandled_exception_filter_guest_va;
    bool process_exit_requested;
    uint32_t process_exit_code;
    char main_module_name[64];
    char main_module_path[STRONGHOLD_WIN32_HLE_MAX_MODULE_PATH];
    char current_directory[STRONGHOLD_WIN32_HLE_MAX_MODULE_PATH];
    bool current_directory_valid;
    StrongholdGuestHeap *process_heap;
    uint32_t process_heap_handle;
    StrongholdWin32HleHeapDiagnostics heap_diagnostics;
    StrongholdWin32HleTlsDiagnostics tls_diagnostics;
    StrongholdWin32HleFlsDiagnostics fls_diagnostics;
    StrongholdWin32HleProcAddressDiagnostics proc_address_diagnostics;
    StrongholdWin32HleCriticalSectionDiagnostics critical_section_diagnostics;
    StrongholdWin32HlePrivateHeap private_heaps[STRONGHOLD_WIN32_HLE_MAX_PRIVATE_HEAPS];
    bool tls_used[STRONGHOLD_WIN32_HLE_TLS_SLOTS];
    bool fls_used[STRONGHOLD_WIN32_HLE_TLS_SLOTS];
    uint32_t fls_callbacks[STRONGHOLD_WIN32_HLE_TLS_SLOTS];
    StrongholdWin32HleTlsThread tls_threads[STRONGHOLD_WIN32_HLE_TLS_THREADS];
    StrongholdWin32HleCriticalSection critical_sections[64];
    StrongholdWin32HleYield yield;
    void *yield_user;
    StrongholdWin32HleDelayMs delay_ms;
    void *delay_user;
    void *handle_ops_user;
    StrongholdWin32HleWriteConsole write_console;
    void *write_console_user;
    StrongholdWin32HleCloseHandle close_handle;
    StrongholdWin32HleSetStdHandle set_std_handle;
    StrongholdWin32HleMessageBoxA message_box_a;
    void *message_box_user;
    struct StrongholdRecompDispatch *dispatch;
    uint32_t ddraw_device_vtable_guest_va;
    uint32_t ddraw_surface_vtable_guest_va;
    bool ddraw_methods_bound;
    void (*ddraw_present)(void *user, uint32_t pixels,
                          uint32_t width, uint32_t height,
                          uint32_t pitch);
    void *ddraw_present_user;
    uint32_t standard_handles[STRONGHOLD_WIN32_HLE_STANDARD_HANDLE_COUNT];
    bool standard_handle_valid[STRONGHOLD_WIN32_HLE_STANDARD_HANDLE_COUNT];
    StrongholdWin32HleFileHandle file_handles[STRONGHOLD_WIN32_HLE_MAX_FILE_HANDLES];
    StrongholdWin32HleFindHandle find_handles[STRONGHOLD_WIN32_HLE_MAX_FIND_HANDLES];
    uint32_t next_find_guest_handle;
    StrongholdWin32HleFindFirst find_first;
    StrongholdWin32HleFindNext find_next;
    StrongholdWin32HleFindClose find_close;
    void *find_ops_user;
    StrongholdWin32HleMutexHandle mutex_handles[STRONGHOLD_WIN32_HLE_MAX_MUTEX_HANDLES];
    uint32_t next_mutex_guest_handle;
    StrongholdWin32HleOpenFile open_file;
    StrongholdWin32HleReadFile read_file;
    StrongholdWin32HleWriteFile write_file;
    StrongholdWin32HleSetFileSize set_file_size;
    StrongholdWin32HleFlushFile flush_file;
    StrongholdWin32HleCloseFile close_file;
    void *file_ops_user;
    StrongholdWin32HlePathExists path_exists;
    void *path_exists_user;
    StrongholdWin32HleCreateDirectory create_directory;
    void *create_directory_user;
    /* Immutable process-start snapshot returned by GetStartupInfoA. */
    uint32_t startup_standard_handles[STRONGHOLD_WIN32_HLE_STANDARD_HANDLE_COUNT];
    bool startup_standard_handle_valid[STRONGHOLD_WIN32_HLE_STANDARD_HANDLE_COUNT];
    StrongholdWin32HleClockRead clock_read;
    void *clock_user;
    StrongholdWin32HleInvokeGuestTimer invoke_guest_timer;
    void *timer_user;
    StrongholdWin32HleTimer timers[STRONGHOLD_WINMM_MAX_TIMERS];
    uint16_t period_refcounts[STRONGHOLD_WINMM_MAX_PERIOD_MS + 1];
    uint32_t next_timer_id;
    StrongholdWin32User32Class user32_classes[STRONGHOLD_WIN32_USER32_MAX_CLASSES];
    StrongholdWin32User32Window user32_windows[STRONGHOLD_WIN32_USER32_MAX_WINDOWS];
    StrongholdWin32User32Message user32_messages[STRONGHOLD_WIN32_USER32_MAX_MESSAGES];
    uint32_t user32_message_head;
    uint32_t user32_message_count;
    volatile uint32_t user32_message_lock;
    uint32_t user32_mouse_buttons;
    uint32_t user32_next_atom;
    uint32_t user32_next_hwnd;
    uint32_t user32_focus_hwnd;
    uint32_t user32_active_hwnd;
    int32_t user32_cursor_x;
    int32_t user32_cursor_y;
    int16_t user32_key_state[256];
    bool user32_quit_posted;
    uint32_t user32_quit_code;
} StrongholdWin32HleContext;

#define STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION UINT32_C(0xC0000005)
#define STRONGHOLD_WIN32_STATUS_PROCESS_EXIT UINT32_C(0xE0000001)
#define STRONGHOLD_WIN32_STATUS_CLOCK_UNAVAILABLE UINT32_C(0xE0000002)

bool stronghold_win32_hle_context_init(
    StrongholdWin32HleContext *context,
    StrongholdGuestMemory *memory);
bool stronghold_win32_hle_attach_process_heap(
    StrongholdWin32HleContext *context,
    StrongholdGuestHeap *heap,
    uint32_t guest_handle);
void stronghold_win32_hle_set_yield(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleYield yield,
    void *user);
void stronghold_win32_hle_set_delay_ms(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleDelayMs delay_ms,
    void *user);
void stronghold_win32_hle_set_handle_ops(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleCloseHandle close_handle,
    StrongholdWin32HleSetStdHandle set_std_handle,
    void *user);
void stronghold_win32_hle_set_console_write(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleWriteConsole write_console,
    void *user);
void stronghold_win32_hle_set_message_box(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleMessageBoxA message_box_a,
    void *user);
void stronghold_win32_hle_set_file_ops(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleOpenFile open_file,
    StrongholdWin32HleReadFile read_file,
    StrongholdWin32HleWriteFile write_file,
    StrongholdWin32HleSetFileSize set_file_size,
    StrongholdWin32HleFlushFile flush_file,
    StrongholdWin32HleCloseFile close_file,
    void *user);
void stronghold_win32_hle_set_path_exists(
    StrongholdWin32HleContext *context,
    StrongholdWin32HlePathExists path_exists,
    void *user);
void stronghold_win32_hle_set_create_directory(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleCreateDirectory create_directory,
    void *user);
void stronghold_win32_hle_set_find_ops(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleFindFirst find_first,
    StrongholdWin32HleFindNext find_next,
    StrongholdWin32HleFindClose find_close,
    void *user);
void stronghold_win32_hle_set_standard_handles(
    StrongholdWin32HleContext *context,
    uint32_t input_handle,
    uint32_t output_handle,
    uint32_t error_handle);
bool stronghold_win32_hle_set_main_module(
    StrongholdWin32HleContext *context,
    uint32_t guest_base,
    const char *module_name);
bool stronghold_win32_hle_set_builtin_module_guest_base(
    StrongholdWin32HleContext *context,
    const char *module_name,
    uint32_t guest_base);
void stronghold_win32_hle_set_clock(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleClockRead clock_read,
    void *clock_user,
    StrongholdWin32HleInvokeGuestTimer invoke_guest_timer,
    void *timer_user);

void stronghold_user32_hle_register_class_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_create_window_ex_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_destroy_window(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_show_window(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_update_window(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_peek_message_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_wait_message(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_post_message_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_message_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_dispatch_message_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_translate_message(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_def_window_proc_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_set_focus(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_focus(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_foreground_window(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_active_window(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_system_metrics(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_cursor_pos(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_set_cursor_pos(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_set_cursor(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_load_cursor_from_file_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_set_window_pos(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_set_rect(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_client_to_screen(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_async_key_state(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_dc(StrongholdX86CpuState *cpu);
void stronghold_gdi32_hle_get_device_caps(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_release_dc(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_begin_paint(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_end_paint(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_client_rect(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_window_rect(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_adjust_window_rect(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_set_window_long_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_window_long_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_set_window_text_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_is_window(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_is_window_visible(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_is_iconic(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_desktop_window(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_set_foreground_window(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_get_menu(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_change_display_settings_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_invalidate_rect(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_validate_rect(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_register_window_message_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_load_cursor_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_load_icon_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_post_message_a(StrongholdX86CpuState *cpu);
void stronghold_user32_hle_post_quit_message(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_set_user32_key_state(
    StrongholdWin32HleContext *context,
    uint8_t key,
    int16_t state);
void stronghold_user32_hle_set_host_mouse_state(
    StrongholdWin32HleContext *context,
    int32_t x,
    int32_t y,
    uint32_t buttons);
void stronghold_user32_hle_set_host_mouse_state_ex(
    StrongholdWin32HleContext *context,
    int32_t x,
    int32_t y,
    uint32_t buttons,
    bool left_double_click);
/* Release only the keyboard keys and mouse buttons injected by the XAM host
 * mapping; this is called when Guide/system UI opens or XAM polling is lost. */
void stronghold_user32_hle_release_host_input(
    StrongholdWin32HleContext *context);
void stronghold_user32_hle_set_host_mouse_wheel(
    StrongholdWin32HleContext *context,
    int32_t x,
    int32_t y,
    int16_t delta,
    uint32_t buttons);
void stronghold_win32_hle_request_user32_quit(
    StrongholdWin32HleContext *context,
    uint32_t exit_code);

void stronghold_ddraw_hle_set_present(
    StrongholdWin32HleContext *context,
    void (*present)(void *user, uint32_t pixels,
                    uint32_t width, uint32_t height,
                    uint32_t pitch),
    void *user);
void stronghold_ddraw_hle_direct_draw_create(StrongholdX86CpuState *cpu);

/* Experimental WINMM.dll timing entry points. */
void stronghold_win32_hle_time_get_time(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_time_get_dev_caps(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_time_begin_period(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_time_end_period(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_time_set_event(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_time_kill_event(StrongholdX86CpuState *cpu);

/* Implemented stdcall-compatible Kernel32 HLE entry points. Coverage is
 * intentionally incomplete; install only implemented stubs in the import
 * table and dispatch table, leaving all other imports unresolved. */
void stronghold_win32_hle_create_file_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_create_file_w(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_read_file(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_write_file(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_write_console_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_write_console_w(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_set_file_pointer(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_set_end_of_file(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_flush_file_buffers(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_file_type(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_create_mutex_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_message_box_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_close_handle(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_set_std_handle(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_std_handle(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_startup_info_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_command_line_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_current_process(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_module_handle_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_proc_address(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_encode_pointer(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_decode_pointer(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_ldr_unload_dll(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_load_library_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_free_library(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_module_file_name_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_set_current_directory_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_last_error(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_set_last_error(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_process_heap(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_create(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_destroy(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_tls_alloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_tls_free(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_tls_get_value(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_tls_set_value(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_fls_alloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_fls_free(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_fls_get_value(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_fls_set_value(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_is_processor_feature_present(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_current_thread_id(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_current_process_id(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_acp(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_oemcp(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_cp_info(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_is_valid_code_page(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_multi_byte_to_wide_char(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_wide_char_to_multi_byte(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_environment_strings_w(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_free_environment_strings_w(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_locale_info_w(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_lcmap_string_w(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_string_type_w(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_compare_string_w(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_user_default_lcid(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_system_default_lcid(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_file_time_to_dos_date_time(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_console_mode(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_locale_info_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_is_valid_locale(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_enum_system_locales_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_compare_string_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_string_type_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_lcmap_string_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_version_ex_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_system_directory_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_windows_directory_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_time_zone_information(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_file_attributes_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_create_directory_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_find_first_file_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_find_next_file_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_find_close(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_console_cp(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_console_output_cp(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_set_environment_variable_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_system_info(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_version(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_are_file_apis_ansi(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_thread_locale(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_user_default_lang_id(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_system_default_lang_id(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_sleep(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_sleep_ex(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_switch_to_thread(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_current_thread(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_set_handle_count(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_system_time_as_file_time(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_raise_exception(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_rtl_unwind(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_set_unhandled_exception_filter(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_unhandled_exception_filter(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_exit_process(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_terminate_process(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_is_debugger_present(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_interlocked_increment(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_interlocked_decrement(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_interlocked_exchange(StrongholdX86CpuState *cpu);
bool stronghold_win32_hle_seed_critical_section(
    StrongholdWin32HleContext *context,
    uint32_t guest_address);
void stronghold_win32_hle_initialize_critical_section(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_initialize_critical_section_and_spin_count(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_delete_critical_section(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_enter_critical_section(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_leave_critical_section(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_alloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_free(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_realloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_size(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_virtual_alloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_virtual_free(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_global_alloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_global_free(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_global_lock(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_global_unlock(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_global_handle(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_environment_strings_a(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_free_environment_strings_a(StrongholdX86CpuState *cpu);

/* Offline-only legacy network/COM adapters. These return truthful unavailable
 * errors and null interface results; they do not emulate multiplayer. */
void stronghold_win32_hle_co_initialize(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_co_create_instance(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_wsa_startup(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_gethostname(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_gethostbyname(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_wsa_cleanup(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_direct_play_create(StrongholdX86CpuState *cpu);

/* Miles Sound System compatibility in explicit no-audio mode. The driver
 * open deliberately fails, which selects the PE32 caller's observed
 * audio-disabled branch; handles, streams and file reads remain null/failed. */
void stronghold_mss32_hle_close_stream(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_set_redist_directory(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_startup(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_wave_out_open(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_allocate_sample_handle(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_minimum_sample_buffer_size(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_mem_alloc_lock(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_init_sample(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_set_sample_type(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_stream_status(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_set_sample_playback_rate(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_open_stream(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_set_stream_loop_count(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_start_stream(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_sample_buffer_ready(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_load_sample_buffer(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_release_sample_handle(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_mem_free_lock(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_close_digital_driver(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_shutdown(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_resume_sample(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_pause_stream(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_stop_sample(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_set_named_sample_file(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_start_sample(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_set_sample_pan(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_set_sample_loop_count(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_file_read(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_file_size(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_set_sample_volume(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_set_stream_volume(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_sample_status(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_end_sample(StrongholdX86CpuState *cpu);
void stronghold_mss32_hle_set_sample_adpcm_block_size(StrongholdX86CpuState *cpu);

/* Bink no-video compatibility mode. BinkOpen always returns NULL because the
 * pinned source package contains no BIK files. Frame operations reject any
 * non-null handle rather than pretending to decode or copy video. */
void stronghold_bink_hle_open_miles(StrongholdX86CpuState *cpu);
void stronghold_bink_hle_set_sound_system(StrongholdX86CpuState *cpu);
void stronghold_bink_hle_close(StrongholdX86CpuState *cpu);
void stronghold_bink_hle_open(StrongholdX86CpuState *cpu);
void stronghold_bink_hle_set_volume(StrongholdX86CpuState *cpu);
void stronghold_bink_hle_do_frame(StrongholdX86CpuState *cpu);
void stronghold_bink_hle_pause(StrongholdX86CpuState *cpu);
void stronghold_bink_hle_dd_surface_type(StrongholdX86CpuState *cpu);
void stronghold_bink_hle_copy_to_buffer(StrongholdX86CpuState *cpu);
void stronghold_bink_hle_next_frame(StrongholdX86CpuState *cpu);
void stronghold_bink_hle_wait(StrongholdX86CpuState *cpu);

/* Explicit offline-only Win32 compatibility: no common dialogs, registry
 * install lookup, or shell execution is fabricated. */
void stronghold_comdlg_hle_get_open_file_name_a(StrongholdX86CpuState *cpu);
void stronghold_comdlg_hle_get_save_file_name_a(StrongholdX86CpuState *cpu);
void stronghold_advapi_hle_reg_open_key_ex_a(StrongholdX86CpuState *cpu);
void stronghold_advapi_hle_reg_query_value_ex_a(StrongholdX86CpuState *cpu);
void stronghold_advapi_hle_reg_close_key(StrongholdX86CpuState *cpu);
void stronghold_shell_hle_execute_a(StrongholdX86CpuState *cpu);
void stronghold_ole_hle_co_uninitialize(StrongholdX86CpuState *cpu);
void stronghold_shfolder_hle_get_path_a(StrongholdX86CpuState *cpu);

#endif
