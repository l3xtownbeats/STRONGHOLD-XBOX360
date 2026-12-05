#include "win32_hle.h"

#include "recomp_call.h"

bool stronghold_win32_hle_context_init(
    StrongholdWin32HleContext *context,
    StrongholdGuestMemory *memory)
{
    if (context == NULL || memory == NULL || memory->bytes == NULL)
        return false;
    context->memory = memory;
    context->last_error = 0u;
    return true;
}

void stronghold_win32_hle_get_last_error(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return;
    StrongholdWin32HleContext *const context =
        (StrongholdWin32HleContext *)cpu->host_context;
    if (context == NULL || context->memory == NULL) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    const uint32_t result = context->last_error;
    if (!stronghold_x86_ret32(cpu, context->memory, 0u)) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

void stronghold_win32_hle_set_last_error(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return;
    StrongholdWin32HleContext *const context =
        (StrongholdWin32HleContext *)cpu->host_context;
    if (context == NULL || context->memory == NULL) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }

    const uint32_t esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (esp > UINT32_MAX - 4u) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    uint32_t value = 0u;
    if (!stronghold_guest_read32(context->memory, esp + 4u, &value) ||
        !stronghold_x86_ret32(cpu, context->memory, 4u)) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    context->last_error = value;
}

