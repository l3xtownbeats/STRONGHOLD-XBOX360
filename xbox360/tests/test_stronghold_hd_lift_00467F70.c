#include "stronghold_hd_lifts.h"

#include "guest_memory.h"
#include "recomp_call.h"
#include "recomp_dispatch.h"
#include "stronghold_hd_resource_lifts.h"
#include "win32_hle.h"
#include "win32_hle_registry.h"
#include "win32_imports.h"

/* Exact HD callback branch fixture: Mss32/internal targets are bounded guest dispatch entries. */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    GUEST_BASE = 0x00400000u,
    GUEST_SIZE = 0x012AB000u,
    STACK_VA = 0x00A00000u,
    RETURN_VA = 0x0040F000u,
    CALLBACK_VA = 0x00467F70u,
    AIL_STATUS_STUB_VA = 0x00A10000u,
    AIL_BUFFER_READY_STUB_VA = 0x00A1000Cu,
    AIL_SAMPLE_BUFFER_READY_IAT = 0x005522B8u,
    AIL_END_SAMPLE_STUB_VA = 0x00A10004u,
    IDLE_CALLBACK_VA = 0x0041E890u,
    STREAM_CALLBACK_VA = 0x00467360u,
    AUDIO_FLAG_A = 0x008586D8u,
    AUDIO_REENTRY = 0x008586DCu,
    AUDIO_ENABLED = 0x009DDE28u,
    AUDIO_SKIP = 0x009DDF7Cu,
    AUDIO_SAMPLE_ACTIVE = 0x009DDE40u,
    AUDIO_SAMPLE_HANDLE = 0x009DDF90u,
    AUDIO_OBJECT = 0x009DDE20u,
    AIL_SAMPLE_STATUS_IAT = 0x005522FCu,
    HD_HANDLE_COUNT_VA = 0x016420C8u,
    HD_HANDLE_PAGES_VA = 0x016420E0u,
    HD_HANDLE_PAGE_VA = 0x01650000u,
    HD_CLOSE_HANDLE_IAT_VA = 0x0055207Cu,
    HD_GET_LAST_ERROR_IAT_VA = 0x00552080u,
    HD_SET_LAST_ERROR_IAT_VA = 0x005520ACu,
    HD_SET_STD_HANDLE_IAT_VA = 0x005520BCu,
    HD_HANDLE_ENTRY_SIZE = 64u
};

typedef struct {
    uint32_t closed_handles[4];
    uint32_t close_calls;
    uint32_t close_error;
    bool close_success;
    uint32_t std_handle_calls;
    uint32_t std_handle_type;
    uint32_t std_handle_value;
    bool std_handle_success;
    uint32_t std_handle_error;
} HandleOpsFixture;

typedef struct {
    uint32_t sample_status;
    uint32_t sample_handle;
    uint32_t sample_calls;
    uint32_t end_sample_calls;
    uint32_t end_sample_handle;
    uint32_t buffer_ready_result;
    uint32_t buffer_ready_calls;
    uint32_t buffer_ready_handle;
} AudioFixture;

static uint8_t guest_arena[GUEST_SIZE];

static void write32(StrongholdGuestMemory *memory, uint32_t address,
                    uint32_t value)
{
    assert(stronghold_guest_write32(memory, address, value));
}

static uint32_t read32(StrongholdGuestMemory *memory, uint32_t address)
{
    uint32_t value = 0u;
    assert(stronghold_guest_read32(memory, address, &value));
    return value;
}

static void audio_ail_sample_status(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL || cpu->memory == NULL || cpu->host_context == NULL) {
        if (cpu != NULL)
            cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    AudioFixture *const fixture = (AudioFixture *)cpu->host_context;
    uint32_t handle = 0u;
    const uint32_t esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (esp > UINT32_MAX - 4u ||
        !stronghold_guest_read32(cpu->memory, esp + 4u, &handle)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    fixture->sample_handle = handle;
    ++fixture->sample_calls;
    cpu->gpr[STRONGHOLD_X86_EAX] = fixture->sample_status;
    if (!stronghold_x86_ret32(cpu, cpu->memory, 4u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

static void audio_end_sample(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL || cpu->memory == NULL || cpu->host_context == NULL) {
        if (cpu != NULL)
            cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    AudioFixture *const fixture = (AudioFixture *)cpu->host_context;
    const uint32_t esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (esp > UINT32_MAX - 4u ||
        !stronghold_guest_read32(
            cpu->memory, esp + 4u, &fixture->end_sample_handle)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    ++fixture->end_sample_calls;
    if (!stronghold_x86_ret32(cpu, cpu->memory, 4u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

static void audio_sample_buffer_ready(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL || cpu->memory == NULL || cpu->host_context == NULL) {
        if (cpu != NULL)
            cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    AudioFixture *const fixture = (AudioFixture *)cpu->host_context;
    const uint32_t esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (esp > UINT32_MAX - 4u ||
        !stronghold_guest_read32(
            cpu->memory, esp + 4u, &fixture->buffer_ready_handle)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    ++fixture->buffer_ready_calls;
    cpu->gpr[STRONGHOLD_X86_EAX] = fixture->buffer_ready_result;
    if (!stronghold_x86_ret32(cpu, cpu->memory, 4u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

static bool fake_close_handle(void *user, uint32_t handle,
                              uint32_t *last_error)
{
    HandleOpsFixture *const fixture = (HandleOpsFixture *)user;
    if (fixture->close_calls >= 4u)
        return false;
    fixture->closed_handles[fixture->close_calls++] = handle;
    *last_error = fixture->close_error;
    return fixture->close_success;
}

static bool fake_set_std_handle(void *user, uint32_t type, uint32_t handle,
                                uint32_t *last_error)
{
    HandleOpsFixture *const fixture = (HandleOpsFixture *)user;
    ++fixture->std_handle_calls;
    fixture->std_handle_type = type;
    fixture->std_handle_value = handle;
    *last_error = fixture->std_handle_error;
    return fixture->std_handle_success;
}

static uint32_t resolve_kernel32_import(StrongholdWin32ImportTable *imports,
                                        const char *name)
{
    StrongholdPe32Import probe = { 0 };
    uint32_t stub_va = 0u;
    (void)strcpy(probe.module, "KERNEL32.dll");
    (void)strcpy(probe.name, name);
    assert(stronghold_win32_import_resolve(imports, &probe, &stub_va));
    return stub_va;
}

static void init_handle_entry(StrongholdGuestMemory *memory,
                              uint32_t index, uint32_t handle)
{
    const uint32_t entry = HD_HANDLE_PAGE_VA + index * HD_HANDLE_ENTRY_SIZE;
    write32(memory, entry, handle);
    write32(memory, entry + 4u, 1u);
    write32(memory, entry + 8u, 0u);
    for (uint32_t offset = 12u; offset < HD_HANDLE_ENTRY_SIZE; offset += 4u)
        write32(memory, entry + offset, 0u);
}

static void prepare_callback(StrongholdX86CpuState *cpu,
                             StrongholdGuestMemory *memory)
{
    cpu->eip = CALLBACK_VA;
    cpu->gpr[STRONGHOLD_X86_ESP] = STACK_VA;
    cpu->exception_code = 0u;
    write32(memory, STACK_VA, RETURN_VA);
    write32(memory, STACK_VA + 4u, 0x11111111u);
    write32(memory, STACK_VA + 8u, 0x22222222u);
    write32(memory, STACK_VA + 12u, 0x33333333u);
    write32(memory, STACK_VA + 16u, 0x44444444u);
    write32(memory, STACK_VA + 20u, 0x55555555u);
}

static void run_callback(StrongholdX86CpuState *cpu,
                         StrongholdGuestMemory *memory)
{
    prepare_callback(cpu, memory);
    stronghold_hd_lift_00467F70(cpu);
    if (cpu->exception_code != 0u) {
        (void)fprintf(stderr,
            "callback fault: code=0x%08X eip=0x%08X esp=0x%08X depth=%u\\n",
            cpu->exception_code, cpu->eip,
            cpu->gpr[STRONGHOLD_X86_ESP], cpu->dispatch_depth);
    }
    assert(cpu->exception_code == 0u);
    assert(cpu->eip == RETURN_VA);
    assert(cpu->gpr[STRONGHOLD_X86_ESP] == STACK_VA + 24u);
}

static void reset_audio_globals(StrongholdGuestMemory *memory)
{
    write32(memory, AUDIO_FLAG_A, 0u);
    write32(memory, AUDIO_REENTRY, 0u);
    write32(memory, AUDIO_ENABLED, 1u);
    write32(memory, AUDIO_SKIP, 0u);
    write32(memory, AUDIO_SAMPLE_ACTIVE, 1u);
    write32(memory, AUDIO_SAMPLE_HANDLE, 0x1234ABCDu);
    write32(memory, AUDIO_OBJECT + 4u, 1u);
    write32(memory, AIL_SAMPLE_BUFFER_READY_IAT, AIL_BUFFER_READY_STUB_VA);
    write32(memory, UINT32_C(0x00552300), AIL_END_SAMPLE_STUB_VA);
    write32(memory, AUDIO_OBJECT + 0x20u, 1u);
    write32(memory, AUDIO_OBJECT + 0x154u, 1u);
    write32(memory, AUDIO_OBJECT + 0x174u, UINT32_MAX);
    write32(memory, AUDIO_OBJECT + 0x178u, UINT32_MAX);
    write32(memory, AUDIO_OBJECT + 0x188u, 0u);
    write32(memory, AUDIO_OBJECT + 0x2464u, 1u);
    write32(memory, AIL_SAMPLE_STATUS_IAT, AIL_STATUS_STUB_VA);
}

int main(void)
{
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext win32_context;
    StrongholdX86CpuState cpu;
    enum { WIN32_EXPORTS = STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS };
    StrongholdWin32ImportBinding import_storage[WIN32_EXPORTS];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry entries[WIN32_EXPORTS + 12];
    StrongholdRecompDispatch dispatch;
    AudioFixture fixture = { 0 };
    HandleOpsFixture handle_ops = {
        .close_success = true,
        .std_handle_success = true
    };
    size_t registered = 0u;

    memset(guest_arena, 0, sizeof(guest_arena));
    assert(stronghold_guest_memory_init(
        &memory, guest_arena, GUEST_BASE, sizeof(guest_arena)));
    assert(stronghold_win32_hle_context_init(&win32_context, &memory));
    stronghold_win32_hle_set_handle_ops(
        &win32_context, fake_close_handle, fake_set_std_handle, &handle_ops);
    assert(stronghold_win32_import_table_init(
        &imports, import_storage, WIN32_EXPORTS));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_recomp_dispatch_init(
        &dispatch, entries, WIN32_EXPORTS + 12u));
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    cpu.host_context = &fixture;
    cpu.win32_hle_context = &win32_context;
    const StrongholdWin32HleRegistryResult registry_result =
        stronghold_win32_hle_register_implemented(
            &imports, &dispatch, STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
            STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE, &registered);
    if (registry_result != STRONGHOLD_WIN32_HLE_REGISTRY_OK) {
        (void)printf(
            "registry_result=%u registered=%zu expected=%u imports=%zu/%zu dispatch=%zu/%zu\\n",
            (unsigned)registry_result, registered, (unsigned)WIN32_EXPORTS,
            imports.count, imports.capacity, dispatch.count, dispatch.capacity);
        return 2;
    }
    assert(registered == WIN32_EXPORTS);
    write32(&memory, HD_HANDLE_COUNT_VA, 32u);
    write32(&memory, HD_HANDLE_PAGES_VA, HD_HANDLE_PAGE_VA);
    write32(&memory, HD_CLOSE_HANDLE_IAT_VA,
            resolve_kernel32_import(&imports, "CloseHandle"));
    write32(&memory, HD_GET_LAST_ERROR_IAT_VA,
            resolve_kernel32_import(&imports, "GetLastError"));
    write32(&memory, HD_SET_LAST_ERROR_IAT_VA,
            resolve_kernel32_import(&imports, "SetLastError"));
    write32(&memory, HD_SET_STD_HANDLE_IAT_VA,
            resolve_kernel32_import(&imports, "SetStdHandle"));

    assert(stronghold_recomp_bind(
        &dispatch, CALLBACK_VA, stronghold_hd_lift_00467F70) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, AIL_STATUS_STUB_VA, audio_ail_sample_status) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, IDLE_CALLBACK_VA, stronghold_hd_lift_0041E890) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, UINT32_C(0x004664A0), stronghold_hd_lift_004664A0) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, AIL_END_SAMPLE_STUB_VA, audio_end_sample) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, UINT32_C(0x005357E1), stronghold_hd_lift_005357E1) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, UINT32_C(0x00535878), stronghold_hd_lift_00535878) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, STREAM_CALLBACK_VA, stronghold_hd_lift_00467360) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, AIL_BUFFER_READY_STUB_VA, audio_sample_buffer_ready) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);

    /* AIL_sample_status == 4 selects the stream/refill function. */
    reset_audio_globals(&memory);
    fixture.sample_status = 4u;
    fixture.buffer_ready_result = UINT32_MAX;
    run_callback(&cpu, &memory);
    assert(fixture.sample_calls == 1u);
    assert(fixture.sample_handle == 0x1234ABCDu);
    assert(fixture.buffer_ready_calls == 1u);
    assert(fixture.buffer_ready_handle == 0x1234ABCDu);
    assert(read32(&memory, AUDIO_REENTRY) == 0u);

    /* Any other sample status selects the idle/stop function. */
    reset_audio_globals(&memory);
    fixture.sample_status = 2u;
    run_callback(&cpu, &memory);
    assert(fixture.sample_calls == 2u);
    assert(read32(&memory, AUDIO_OBJECT + 0x20u) == 0u);
    assert(read32(&memory, AUDIO_OBJECT + 0x154u) == 0u);
    assert(read32(&memory, AUDIO_OBJECT + 0x174u) == UINT32_MAX);
    assert(read32(&memory, AUDIO_OBJECT + 0x178u) == UINT32_MAX);
    assert(read32(&memory, AUDIO_OBJECT + 0x188u) == 1u);
    assert(read32(&memory, AUDIO_OBJECT + 0x2464u) == 0u);
    assert(read32(&memory, AUDIO_FLAG_A) == 0u);
    assert(read32(&memory, AUDIO_REENTRY) == 0u);

    /* A ready buffer enters the larger refill/copy branch, which remains
     * fail-closed until its internal copy and AIL_load_sample_buffer lifts land. */
    reset_audio_globals(&memory);
    fixture.sample_status = 4u;
    fixture.buffer_ready_result = 0u;
    prepare_callback(&cpu, &memory);
    stronghold_hd_lift_00467F70(&cpu);
    assert(cpu.exception_code == UINT32_C(0xE0000001));
    assert(fixture.buffer_ready_calls == 2u);
    assert(read32(&memory, AUDIO_REENTRY) == 0u);

    /* Non-empty sample and queued-buffer indices exercise the real
     * AIL_end_sample stdcall and two cdecl resource-release guest calls. */
    reset_audio_globals(&memory);
    fixture.sample_status = 2u;
    init_handle_entry(&memory, 7u, 0x12340007u);
    init_handle_entry(&memory, 9u, 0x12340009u);
    write32(&memory, AUDIO_OBJECT + 0x174u, 7u);
    write32(&memory, AUDIO_OBJECT + 0x178u, 9u);
    run_callback(&cpu, &memory);
    assert(fixture.end_sample_calls == 1u);
    assert(fixture.end_sample_handle == 0x1234ABCDu);
    assert(handle_ops.close_calls == 2u);
    assert(handle_ops.closed_handles[0] == 0x12340007u);
    assert(handle_ops.closed_handles[1] == 0x12340009u);
    assert(read32(&memory, HD_HANDLE_PAGE_VA + 7u * HD_HANDLE_ENTRY_SIZE) == UINT32_MAX);
    assert(read32(&memory, HD_HANDLE_PAGE_VA + 9u * HD_HANDLE_ENTRY_SIZE) == UINT32_MAX);
    uint8_t handle_flag = 0xFFu;
    assert(stronghold_guest_read8(
        &memory, HD_HANDLE_PAGE_VA + 7u * HD_HANDLE_ENTRY_SIZE + 4u,
        &handle_flag));
    assert(handle_flag == 0u);
    handle_flag = 0xFFu;
    assert(stronghold_guest_read8(
        &memory, HD_HANDLE_PAGE_VA + 9u * HD_HANDLE_ENTRY_SIZE + 4u,
        &handle_flag));
    assert(handle_flag == 0u);
    assert(win32_context.critical_sections[0].owner_thread_id == 0u);
    assert(win32_context.critical_sections[1].owner_thread_id == 0u);
    assert(read32(&memory, AUDIO_OBJECT + 0x174u) == UINT32_MAX);

    /* OS CloseHandle failure still invalidates the HD slots, preserves the
     * Win32 LastError value, and releases each per-entry critical section. */
    reset_audio_globals(&memory);
    fixture.sample_status = 2u;
    handle_ops.close_success = false;
    handle_ops.close_error = 6u;
    init_handle_entry(&memory, 11u, 0x1234000Bu);
    init_handle_entry(&memory, 12u, 0x1234000Cu);
    write32(&memory, AUDIO_OBJECT + 0x174u, 11u);
    write32(&memory, AUDIO_OBJECT + 0x178u, 12u);
    run_callback(&cpu, &memory);
    assert(handle_ops.close_calls == 4u);
    assert(handle_ops.closed_handles[2] == 0x1234000Bu);
    assert(handle_ops.closed_handles[3] == 0x1234000Cu);
    assert(read32(&memory, HD_HANDLE_PAGE_VA + 11u * HD_HANDLE_ENTRY_SIZE) == UINT32_MAX);
    assert(read32(&memory, HD_HANDLE_PAGE_VA + 12u * HD_HANDLE_ENTRY_SIZE) == UINT32_MAX);
    handle_flag = 0xFFu;
    assert(stronghold_guest_read8(
        &memory, HD_HANDLE_PAGE_VA + 11u * HD_HANDLE_ENTRY_SIZE + 4u,
        &handle_flag));
    assert(handle_flag == 0u);
    handle_flag = 0xFFu;
    assert(stronghold_guest_read8(
        &memory, HD_HANDLE_PAGE_VA + 12u * HD_HANDLE_ENTRY_SIZE + 4u,
        &handle_flag));
    assert(handle_flag == 0u);
    assert(win32_context.tls_threads[0].last_error == 6u);
    assert(win32_context.critical_sections[2].owner_thread_id == 0u);
    assert(win32_context.critical_sections[3].owner_thread_id == 0u);
    handle_ops.close_success = true;
    handle_ops.close_error = 0u;

    assert(read32(&memory, AUDIO_OBJECT + 0x178u) == UINT32_MAX);
    assert(read32(&memory, AUDIO_OBJECT + 0x188u) == 1u);
    assert(read32(&memory, AUDIO_FLAG_A) == 0u);
    assert(read32(&memory, AUDIO_REENTRY) == 0u);

    /* The callback's first three source gates return without touching guard. */
    reset_audio_globals(&memory);
    write32(&memory, AUDIO_FLAG_A, 1u);
    run_callback(&cpu, &memory);
    assert(fixture.sample_calls == 5u && read32(&memory, AUDIO_REENTRY) == 0u);

    reset_audio_globals(&memory);
    write32(&memory, AUDIO_REENTRY, 1u);
    run_callback(&cpu, &memory);
    assert(fixture.sample_calls == 5u && read32(&memory, AUDIO_REENTRY) == 1u);

    reset_audio_globals(&memory);
    write32(&memory, AUDIO_ENABLED, 0u);
    run_callback(&cpu, &memory);
    assert(fixture.sample_calls == 5u && read32(&memory, AUDIO_REENTRY) == 0u);

    /* Busy/skip and no-active-sample paths set then clear the re-entry guard. */
    reset_audio_globals(&memory);
    write32(&memory, AUDIO_SKIP, 1u);
    run_callback(&cpu, &memory);
    assert(fixture.sample_calls == 5u && read32(&memory, AUDIO_REENTRY) == 0u);

    reset_audio_globals(&memory);
    write32(&memory, AUDIO_SAMPLE_ACTIVE, 0u);
    run_callback(&cpu, &memory);
    assert(fixture.sample_calls == 5u && read32(&memory, AUDIO_REENTRY) == 0u);

    /* An unresolved Mss32 IAT target fails closed and clears the busy guard. */
    reset_audio_globals(&memory);
    write32(&memory, AIL_SAMPLE_STATUS_IAT, 0x00A20000u);
    prepare_callback(&cpu, &memory);
    stronghold_hd_lift_00467F70(&cpu);
    assert(cpu.exception_code == UINT32_C(0xE0000001));
    assert(read32(&memory, AUDIO_REENTRY) == 0u);

    puts("stronghold_hd_lift_00467F70: PASS");
    return 0;
}
