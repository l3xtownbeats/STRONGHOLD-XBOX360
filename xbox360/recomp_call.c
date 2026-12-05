#include "recomp_call.h"

bool stronghold_x86_push32(StrongholdX86CpuState *cpu,
                           StrongholdGuestMemory *memory,
                           uint32_t value)
{
    if (cpu == NULL || memory == NULL)
        return false;
    const uint32_t old_esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (old_esp < 4u)
        return false;
    const uint32_t new_esp = old_esp - 4u;
    if (!stronghold_guest_write32(memory, new_esp, value))
        return false;
    cpu->gpr[STRONGHOLD_X86_ESP] = new_esp;
    return true;
}

bool stronghold_x86_pop32(StrongholdX86CpuState *cpu,
                          const StrongholdGuestMemory *memory,
                          uint32_t *value)
{
    if (cpu == NULL || memory == NULL || value == NULL)
        return false;
    const uint32_t old_esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (old_esp > UINT32_MAX - 4u)
        return false;
    uint32_t popped = 0u;
    if (!stronghold_guest_read32(memory, old_esp, &popped))
        return false;
    cpu->gpr[STRONGHOLD_X86_ESP] = old_esp + 4u;
    *value = popped;
    return true;
}

bool stronghold_x86_call32(StrongholdX86CpuState *cpu,
                           StrongholdGuestMemory *memory,
                           uint32_t target_va)
{
    if (cpu == NULL || memory == NULL)
        return false;
    const uint32_t return_va = cpu->eip;
    if (!stronghold_x86_push32(cpu, memory, return_va))
        return false;
    cpu->eip = target_va;
    return true;
}

bool stronghold_x86_ret32(StrongholdX86CpuState *cpu,
                          const StrongholdGuestMemory *memory,
                          uint16_t stack_cleanup_bytes)
{
    if (cpu == NULL || memory == NULL)
        return false;
    const uint32_t old_esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (old_esp > UINT32_MAX - 4u)
        return false;
    const uint64_t new_esp = (uint64_t)old_esp + 4u + stack_cleanup_bytes;
    if (new_esp > UINT32_MAX)
        return false;
    uint32_t return_va = 0u;
    if (!stronghold_guest_read32(memory, old_esp, &return_va))
        return false;
    cpu->gpr[STRONGHOLD_X86_ESP] = (uint32_t)new_esp;
    cpu->eip = return_va;
    return true;
}
