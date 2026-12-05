#include "stronghold_hd_lifts.h"

#include "guest_memory.h"
#include "recomp_call.h"
#include "recomp_dispatch.h"

/* Exact HD callback branch fixture: Mss32/internal targets are bounded guest dispatch entries. */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    GUEST_BASE = 0x00400000u,
    GUEST_SIZE = 0x00700000u,
    STACK_VA = 0x00A00000u,
    RETURN_VA = 0x0040F000u,
    CALLBACK_VA = 0x00467F70u,
    AIL_STATUS_STUB_VA = 0x00A10000u,
    AIL_BUFFER_READY_STUB_VA = 0x00A1000Cu,
    AIL_SAMPLE_BUFFER_READY_IAT = 0x005522B8u,
    AIL_STOP_STUB_VA = 0x00A10004u,
    RESOURCE_RELEASE_STUB_VA = 0x00A10008u,
    IDLE_CALLBACK_VA = 0x0041E890u,
    STREAM_CALLBACK_VA = 0x00467360u,
    AUDIO_FLAG_A = 0x008586D8u,
    AUDIO_REENTRY = 0x008586DCu,
    AUDIO_ENABLED = 0x009DDE28u,
    AUDIO_SKIP = 0x009DDF7Cu,
    AUDIO_SAMPLE_ACTIVE = 0x009DDE40u,
    AUDIO_SAMPLE_HANDLE = 0x009DDF90u,
    AUDIO_OBJECT = 0x009DDE20u,
    AIL_SAMPLE_STATUS_IAT = 0x005522FCu
};

typedef struct {
    uint32_t sample_status;
    uint32_t sample_handle;
    uint32_t sample_calls;
    uint32_t stop_sample_calls;
    uint32_t stop_sample_handle;
    uint32_t release_handle_calls;
    uint32_t released_handles[2];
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

static void audio_stop_sample(StrongholdX86CpuState *cpu)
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
            cpu->memory, esp + 4u, &fixture->stop_sample_handle)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    ++fixture->stop_sample_calls;
    if (!stronghold_x86_ret32(cpu, cpu->memory, 4u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

static void audio_release_handle(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL || cpu->memory == NULL || cpu->host_context == NULL) {
        if (cpu != NULL)
            cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    AudioFixture *const fixture = (AudioFixture *)cpu->host_context;
    const uint32_t esp = cpu->gpr[STRONGHOLD_X86_ESP];
    uint32_t value = 0u;
    if (esp > UINT32_MAX - 4u ||
        !stronghold_guest_read32(cpu->memory, esp + 4u, &value) ||
        fixture->release_handle_calls >= 2u) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    fixture->released_handles[fixture->release_handle_calls++] = value;
    /* 0x535878 is cdecl; the caller performs stack cleanup. */
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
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
    write32(memory, UINT32_C(0x00552300), AIL_STOP_STUB_VA);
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
    StrongholdX86CpuState cpu;
    StrongholdRecompEntry entries[8];
    StrongholdRecompDispatch dispatch;
    AudioFixture fixture = { 0 };

    memset(guest_arena, 0, sizeof(guest_arena));
    assert(stronghold_guest_memory_init(
        &memory, guest_arena, GUEST_BASE, sizeof(guest_arena)));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_recomp_dispatch_init(&dispatch, entries, 8u));
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    cpu.host_context = &fixture;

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
        &dispatch, AIL_STOP_STUB_VA, audio_stop_sample) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, RESOURCE_RELEASE_STUB_VA, audio_release_handle) ==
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
     * AIL_stop_sample stdcall and two cdecl resource-release guest calls. */
    reset_audio_globals(&memory);
    fixture.sample_status = 2u;
    write32(&memory, AUDIO_OBJECT + 0x174u, 7u);
    write32(&memory, AUDIO_OBJECT + 0x178u, 9u);
    run_callback(&cpu, &memory);
    assert(fixture.stop_sample_calls == 1u);
    assert(fixture.stop_sample_handle == 0x1234ABCDu);
    assert(fixture.release_handle_calls == 2u);
    assert(fixture.released_handles[0] == 7u);
    assert(fixture.released_handles[1] == 9u);
    assert(read32(&memory, AUDIO_OBJECT + 0x174u) == UINT32_MAX);
    assert(read32(&memory, AUDIO_OBJECT + 0x178u) == UINT32_MAX);
    assert(read32(&memory, AUDIO_OBJECT + 0x188u) == 1u);
    assert(read32(&memory, AUDIO_FLAG_A) == 0u);
    assert(read32(&memory, AUDIO_REENTRY) == 0u);

    /* The callback's first three source gates return without touching guard. */
    reset_audio_globals(&memory);
    write32(&memory, AUDIO_FLAG_A, 1u);
    run_callback(&cpu, &memory);
    assert(fixture.sample_calls == 4u && read32(&memory, AUDIO_REENTRY) == 0u);

    reset_audio_globals(&memory);
    write32(&memory, AUDIO_REENTRY, 1u);
    run_callback(&cpu, &memory);
    assert(fixture.sample_calls == 4u && read32(&memory, AUDIO_REENTRY) == 1u);

    reset_audio_globals(&memory);
    write32(&memory, AUDIO_ENABLED, 0u);
    run_callback(&cpu, &memory);
    assert(fixture.sample_calls == 4u && read32(&memory, AUDIO_REENTRY) == 0u);

    /* Busy/skip and no-active-sample paths set then clear the re-entry guard. */
    reset_audio_globals(&memory);
    write32(&memory, AUDIO_SKIP, 1u);
    run_callback(&cpu, &memory);
    assert(fixture.sample_calls == 4u && read32(&memory, AUDIO_REENTRY) == 0u);

    reset_audio_globals(&memory);
    write32(&memory, AUDIO_SAMPLE_ACTIVE, 0u);
    run_callback(&cpu, &memory);
    assert(fixture.sample_calls == 4u && read32(&memory, AUDIO_REENTRY) == 0u);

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
