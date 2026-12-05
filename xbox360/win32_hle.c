#include "win32_hle.h"

#include "recomp_call.h"

#include <string.h>

enum {
    HEAP_NO_SERIALIZE = 0x00000001u,
    HEAP_ZERO_MEMORY = 0x00000008u,
    MEM_COMMIT_RESERVE = 0x00003000u,
    MEM_RELEASE = 0x00008000u,
    PAGE_READONLY = 0x02u,
    PAGE_READWRITE = 0x04u,
    PAGE_EXECUTE = 0x10u,
    PAGE_EXECUTE_READ = 0x20u,
    PAGE_EXECUTE_READWRITE = 0x40u,
    GUEST_PAGE_SIZE = 0x1000u,
    DEFAULT_PRIVATE_HEAP_SIZE = 0x10000u,
    MAX_PRIVATE_HEAP_SIZE = 0x01000000u
};

static StrongholdWin32HleTlsThread *find_tls_thread(
    StrongholdWin32HleContext *context, uint32_t thread_id, bool create);
static uint32_t *thread_last_error(
    StrongholdWin32HleContext *context,
    StrongholdX86CpuState *cpu,
    bool create);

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
    context->last_error = 0u;
    context->process_heap = NULL;
    context->process_heap_handle = 0u;
    memset(context->private_heaps, 0, sizeof(context->private_heaps));
    memset(context->tls_used, 0, sizeof(context->tls_used));
    memset(context->tls_threads, 0, sizeof(context->tls_threads));
    memset(context->critical_sections, 0, sizeof(context->critical_sections));
    context->yield = NULL;
    context->yield_user = NULL;
    context->clock_read = NULL;
    context->clock_user = NULL;
    context->invoke_guest_timer = NULL;
    context->timer_user = NULL;
    memset(context->timers, 0, sizeof(context->timers));
    memset(context->period_refcounts, 0, sizeof(context->period_refcounts));
    context->next_timer_id = 1u;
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

void stronghold_win32_hle_get_tick_count(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint64_t now_us = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (context->clock_read == NULL ||
        !context->clock_read(context->clock_user, &now_us)) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_CLOCK_UNAVAILABLE;
        return;
    }

    /* GetTickCount is a wrapping 32-bit millisecond counter. */
    cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)(now_us / 1000u);
    (void)finish_stdcall(cpu, context, 0u);
}

void stronghold_win32_hle_query_performance_counter(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    uint64_t now_us = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (context->clock_read == NULL ||
        !context->clock_read(context->clock_user, &now_us)) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_CLOCK_UNAVAILABLE;
        return;
    }
    if (!stronghold_guest_write64(context->memory, args[0], now_us)) {
        raise_guest_access_violation(cpu);
        return;
    }

    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
    (void)finish_stdcall(cpu, context, 4u);
}

void stronghold_win32_hle_query_performance_frequency(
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
    /* The HLE clock source is expressed in microseconds. */
    if (!stronghold_guest_write64(context->memory, args[0],
                                  UINT64_C(1000000))) {
        raise_guest_access_violation(cpu);
        return;
    }

    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
    (void)finish_stdcall(cpu, context, 4u);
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
    lock_metadata(&guest_heap_metadata_lock, context);
    StrongholdGuestHeap *const heap = resolve_heap(context, args[0]);
    if (heap == NULL ||
        (args[1] & ~(HEAP_NO_SERIALIZE | HEAP_ZERO_MEMORY)) != 0u)
        goto failed;
    const uint32_t size = args[2] == 0u ? 1u : args[2];
    if (!stronghold_guest_heap_alloc(heap, size, 8u, &address))
        goto failed;
    if ((args[1] & HEAP_ZERO_MEMORY) != 0u &&
        !zero_guest_range(context->memory, address, size)) {
        (void)stronghold_guest_heap_free(heap, address);
        goto failed;
    }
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
    const bool valid_protection = args[3] == PAGE_READONLY ||
        args[3] == PAGE_READWRITE || args[3] == PAGE_EXECUTE ||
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
        args[1] == 0u && args[2] == MEM_RELEASE &&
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
    lock_metadata(&guest_heap_metadata_lock, context);
    if (context->process_heap == NULL ||
        (args[0] & ~HEAP_NO_SERIALIZE) != 0u)
        goto failed;
    if (args[2] != 0u) {
        size = args[2];
        if (args[1] > size) goto failed;
    } else {
        size = args[1] > DEFAULT_PRIVATE_HEAP_SIZE
            ? args[1] : DEFAULT_PRIVATE_HEAP_SIZE;
    }
    if (size == 0u || size > MAX_PRIVATE_HEAP_SIZE ||
        size > UINT32_MAX - (GUEST_PAGE_SIZE - 1u))
        goto failed;
    size = (size + GUEST_PAGE_SIZE - 1u) & ~(GUEST_PAGE_SIZE - 1u);
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_PRIVATE_HEAPS; ++i) {
        StrongholdWin32HlePrivateHeap *const slot = &context->private_heaps[i];
        if (slot->active) continue;
        if (!stronghold_guest_heap_alloc(context->process_heap, size,
                                         GUEST_PAGE_SIZE, &arena_address))
            goto failed;
        if (!stronghold_guest_heap_init(
                &slot->heap, context->memory, arena_address, size,
                slot->blocks, STRONGHOLD_WIN32_HLE_PRIVATE_HEAP_BLOCKS)) {
            (void)stronghold_guest_heap_free(context->process_heap, arena_address);
            goto failed;
        }
        slot->handle = 0x48450000u | (uint32_t)(i + 1u);
        slot->arena_address = arena_address;
        slot->arena_size = size;
        slot->active = true;
        const uint32_t created_handle = slot->handle;
        unlock_metadata(&guest_heap_metadata_lock);
        cpu->gpr[STRONGHOLD_X86_EAX] = created_handle;
        return;
    }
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

void stronghold_win32_hle_tls_alloc(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    if (cpu == NULL) return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu); return;
    }
    if (!finish_stdcall(cpu, context, 0u)) return;
    lock_metadata(&guest_tls_metadata_lock, context);
    for (uint32_t i = 0u; i < STRONGHOLD_WIN32_HLE_TLS_SLOTS; ++i) {
        if (!context->tls_used[i]) {
            context->tls_used[i] = true;
            *thread_last_error(context, cpu, true) = 0u;
            unlock_metadata(&guest_tls_metadata_lock);
            cpu->gpr[STRONGHOLD_X86_EAX] = i;
            return;
        }
    }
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
    if (args[0] >= STRONGHOLD_WIN32_HLE_TLS_SLOTS ||
        !context->tls_used[args[0]]) {
        *thread_last_error(context, cpu, true) = 87u;
    } else {
        StrongholdWin32HleTlsThread *const thread =
            find_tls_thread(context, cpu->thread_id, false);
        if (thread != NULL)
            value = thread->values[args[0]];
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
    *thread_last_error(context, cpu, true) = 0u;
    unlock_metadata(&guest_tls_metadata_lock);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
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
    const uint32_t address = args[0];
    if (address == 0u || (address & 3u) != 0u ||
        (uint64_t)address + 24u > UINT64_C(0x100000000)) {
        raise_guest_access_violation(cpu);
        return;
    }

    lock_guest_cs_table();
    StrongholdWin32HleCriticalSection *const slot =
        find_critical_section(context, address, true);
    if (slot == NULL || slot->owner_thread_id != 0u) {
        unlock_guest_cs_table();
        raise_guest_access_violation(cpu);
        return;
    }
    slot->owner_thread_id = 0u;
    slot->recursion_count = 0u;
    const bool initialized =
        stronghold_guest_write32(context->memory, address, 0u) &&
        write_critical_section_state(context, address, 0u, 0u) &&
        stronghold_guest_write32(context->memory, address + 16u, 0u) &&
        stronghold_guest_write32(context->memory, address + 20u, 0u);
    if (!initialized)
        slot->active = false;
    unlock_guest_cs_table();
    if (!initialized)
        raise_guest_access_violation(cpu);
}

void stronghold_win32_hle_delete_critical_section(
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

    lock_guest_cs_table();
    StrongholdWin32HleCriticalSection *const slot =
        find_critical_section(context, args[0], false);
    if (slot == NULL || slot->owner_thread_id != 0u) {
        unlock_guest_cs_table();
        raise_guest_access_violation(cpu);
        return;
    }
    slot->active = false;
    const bool cleared =
        zero_guest_range(context->memory, args[0], 24u);
    unlock_guest_cs_table();
    if (!cleared)
        raise_guest_access_violation(cpu);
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

    lock_guest_cs_table();
    StrongholdWin32HleCriticalSection *const slot =
        find_critical_section(context, args[0], false);
    if (slot == NULL || slot->owner_thread_id != thread_id ||
        slot->recursion_count == 0u) {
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
    if (!written)
        raise_guest_access_violation(cpu);
}

/* WINMM.dll status codes and the subset of timer flags supported by this
 * deterministic host scheduler. Callback event objects and synchronous-kill
 * semantics are deliberately not emulated. */
enum {
    WINMM_MMSYSERR_NOERROR = 0u,
    WINMM_MMSYSERR_INVALPARAM = 11u,
    WINMM_TIMERR_NOCANDO = 97u,
    WINMM_TIME_PERIODIC = 0x0001u,
    WINMM_TIMECAPS_BYTES = 8u
};

void stronghold_win32_hle_time_get_time(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint64_t now_us = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 0u))
        return;
    if (context->clock_read == NULL ||
        !context->clock_read(context->clock_user, &now_us)) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_CLOCK_UNAVAILABLE;
        return;
    }

    /* WinMM timeGetTime is a wrapping 32-bit millisecond counter. */
    cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)(now_us / 1000u);
}

void stronghold_win32_hle_time_get_dev_caps(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];
    uint32_t ignored = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 2u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 8u))
        return;

    if (args[1] < WINMM_TIMECAPS_BYTES) {
        cpu->gpr[STRONGHOLD_X86_EAX] = WINMM_MMSYSERR_INVALPARAM;
        return;
    }

    /* TIMECAPS is two UINT fields: wPeriodMin and wPeriodMax. Probe both
     * destinations before either write to avoid a partial structure update. */
    if (!stronghold_guest_read32(context->memory, args[0], &ignored) ||
        (uint64_t)args[0] + 4u > UINT32_MAX ||
        !stronghold_guest_read32(context->memory, args[0] + 4u, &ignored) ||
        !stronghold_guest_write32(context->memory, args[0], 1u) ||
        !stronghold_guest_write32(context->memory, args[0] + 4u,
                                  STRONGHOLD_WINMM_MAX_PERIOD_MS)) {
        raise_guest_access_violation(cpu);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = WINMM_MMSYSERR_NOERROR;
}

void stronghold_win32_hle_time_begin_period(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    uint32_t result = WINMM_MMSYSERR_NOERROR;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    if (args[0] == 0u || args[0] > STRONGHOLD_WINMM_MAX_PERIOD_MS ||
        context->period_refcounts[args[0]] == UINT16_MAX) {
        result = WINMM_TIMERR_NOCANDO;
    } else {
        ++context->period_refcounts[args[0]];
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

void stronghold_win32_hle_time_end_period(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    uint32_t result = WINMM_MMSYSERR_NOERROR;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    if (args[0] == 0u || args[0] > STRONGHOLD_WINMM_MAX_PERIOD_MS ||
        context->period_refcounts[args[0]] == 0u) {
        result = WINMM_TIMERR_NOCANDO;
    } else {
        --context->period_refcounts[args[0]];
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

void stronghold_win32_hle_time_set_event(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[5];
    uint64_t now_us = 0u;
    uint64_t delay_us = 0u;
    StrongholdWin32HleTimer *slot = NULL;
    uint32_t timer_id = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 5u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 20u))
        return;

    /* Support function callbacks and one-shot/periodic timers only. Other
     * callback modes need event-object emulation and fail closed. */
    if (args[0] == 0u || args[1] > STRONGHOLD_WINMM_MAX_PERIOD_MS ||
        args[2] == 0u || (args[4] & ~WINMM_TIME_PERIODIC) != 0u ||
        context->clock_read == NULL || context->invoke_guest_timer == NULL) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    if (!context->clock_read(context->clock_user, &now_us)) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_CLOCK_UNAVAILABLE;
        return;
    }
    delay_us = (uint64_t)args[0] * 1000u;
    if (delay_us == 0u || now_us > UINT64_MAX - delay_us) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    for (size_t i = 0u; i < STRONGHOLD_WINMM_MAX_TIMERS; ++i) {
        if (!context->timers[i].active) {
            slot = &context->timers[i];
            break;
        }
    }
    if (slot == NULL) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    /* At most eight IDs are live, so nine candidates guarantee a free ID
     * unless the counter wraps through an impossible full 32-bit live set. */
    for (size_t attempt = 0u; attempt <= STRONGHOLD_WINMM_MAX_TIMERS; ++attempt) {
        bool in_use = false;
        timer_id = context->next_timer_id++;
        if (timer_id == 0u) {
            timer_id = context->next_timer_id++;
            if (timer_id == 0u)
                timer_id = 1u;
        }
        for (size_t i = 0u; i < STRONGHOLD_WINMM_MAX_TIMERS; ++i) {
            if (context->timers[i].active &&
                context->timers[i].id == timer_id) {
                in_use = true;
                break;
            }
        }
        if (!in_use)
            break;
        timer_id = 0u;
    }
    if (timer_id == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    slot->id = timer_id;
    slot->callback_va = args[2];
    slot->user = args[3];
    slot->delay_ms = args[0];
    slot->resolution_ms = args[1];
    slot->event_flags = args[4];
    slot->next_due_us = now_us + delay_us;
    slot->active = true;
    cpu->gpr[STRONGHOLD_X86_EAX] = timer_id;
}

void stronghold_win32_hle_time_kill_event(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    uint32_t result = WINMM_TIMERR_NOCANDO;

    if (cpu == NULL)
        return;
    if (context == NULL || !read_stdcall_args(cpu, context, 1u, args)) {
        raise_guest_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    for (size_t i = 0u; i < STRONGHOLD_WINMM_MAX_TIMERS; ++i) {
        StrongholdWin32HleTimer *const timer = &context->timers[i];
        if (timer->active && timer->id == args[0]) {
            timer->active = false;
            result = WINMM_MMSYSERR_NOERROR;
            break;
        }
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

bool stronghold_win32_hle_pump_timers(
    StrongholdWin32HleContext *context,
    size_t *callbacks_dispatched)
{
    uint64_t now_us = 0u;
    size_t dispatched = 0u;
    bool any_active = false;

    if (callbacks_dispatched != NULL)
        *callbacks_dispatched = 0u;
    if (context == NULL || context->memory == NULL ||
        context->clock_read == NULL || context->invoke_guest_timer == NULL)
        return false;

    for (size_t i = 0u; i < STRONGHOLD_WINMM_MAX_TIMERS; ++i)
        any_active = any_active || context->timers[i].active;
    if (!any_active)
        return true;
    if (!context->clock_read(context->clock_user, &now_us))
        return false;

    for (size_t i = 0u; i < STRONGHOLD_WINMM_MAX_TIMERS; ++i) {
        StrongholdWin32HleTimer *const timer = &context->timers[i];
        uint32_t callback_args[5];
        uint64_t interval_us = 0u;

        if (!timer->active || now_us < timer->next_due_us)
            continue;

        callback_args[0] = timer->id;
        callback_args[1] = 0u; /* reserved by the WinMM callback contract */
        callback_args[2] = timer->user;
        callback_args[3] = 0u;
        callback_args[4] = 0u;

        if ((timer->event_flags & WINMM_TIME_PERIODIC) == 0u) {
            timer->active = false;
        } else {
            interval_us = (uint64_t)timer->delay_ms * 1000u;
            if (interval_us == 0u) {
                timer->active = false;
            } else {
                const uint64_t missed = (now_us - timer->next_due_us) /
                                        interval_us + 1u;
                if (missed > (UINT64_MAX - timer->next_due_us) / interval_us) {
                    timer->active = false;
                } else {
                    /* Preserve the original cadence but skip missed ticks:
                     * one pump never emits an unbounded callback burst. */
                    timer->next_due_us += missed * interval_us;
                }
            }
        }

        if (!context->invoke_guest_timer(
                context->timer_user, timer->callback_va, callback_args)) {
            if (callbacks_dispatched != NULL)
                *callbacks_dispatched = dispatched;
            return false;
        }
        ++dispatched;
    }

    if (callbacks_dispatched != NULL)
        *callbacks_dispatched = dispatched;
    return true;
}

