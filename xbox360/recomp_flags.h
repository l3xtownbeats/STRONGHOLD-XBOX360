#ifndef STRONGHOLD_RECOMP_FLAGS_H
#define STRONGHOLD_RECOMP_FLAGS_H

#include <stdint.h>

#include "recomp_cpu.h"

enum {
    STRONGHOLD_X86_AF = 1u << 4
};

/* Deterministic 32-bit x86 integer operations used by lifted C helpers.
 * A NULL CPU pointer computes the result without modifying guest flags. */
uint32_t stronghold_x86_add32(StrongholdX86CpuState *cpu,
                              uint32_t left, uint32_t right);
uint32_t stronghold_x86_sub32(StrongholdX86CpuState *cpu,
                              uint32_t left, uint32_t right);
uint32_t stronghold_x86_logic32(StrongholdX86CpuState *cpu,
                                uint32_t result);
uint32_t stronghold_x86_inc32(StrongholdX86CpuState *cpu, uint32_t value);
uint32_t stronghold_x86_dec32(StrongholdX86CpuState *cpu, uint32_t value);

#endif
