#ifndef STRONGHOLD_RECOMP_CALL_H
#define STRONGHOLD_RECOMP_CALL_H

#include <stdbool.h>
#include <stdint.h>

#include "guest_memory.h"
#include "recomp_cpu.h"

/* Guest x86 stack/call primitives. ESP and return addresses remain guest VAs. */
bool stronghold_x86_push32(StrongholdX86CpuState *cpu,
                           StrongholdGuestMemory *memory,
                           uint32_t value);
bool stronghold_x86_pop32(StrongholdX86CpuState *cpu,
                          const StrongholdGuestMemory *memory,
                          uint32_t *value);
bool stronghold_x86_call32(StrongholdX86CpuState *cpu,
                           StrongholdGuestMemory *memory,
                           uint32_t target_va);
bool stronghold_x86_ret32(StrongholdX86CpuState *cpu,
                          const StrongholdGuestMemory *memory,
                          uint16_t stack_cleanup_bytes);

#endif
