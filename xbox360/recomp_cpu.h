#ifndef STRONGHOLD_RECOMP_CPU_H
#define STRONGHOLD_RECOMP_CPU_H

#include <stdbool.h>
#include <stdint.h>

/* Register numbering matches the 32-bit x86 encoding used by pcrecomp:
 * EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI. */
typedef enum {
    STRONGHOLD_X86_EAX = 0,
    STRONGHOLD_X86_ECX,
    STRONGHOLD_X86_EDX,
    STRONGHOLD_X86_EBX,
    STRONGHOLD_X86_ESP,
    STRONGHOLD_X86_EBP,
    STRONGHOLD_X86_ESI,
    STRONGHOLD_X86_EDI
} StrongholdX86Register;

enum {
    STRONGHOLD_X86_CF = 1u << 0,
    STRONGHOLD_X86_FIXED = 1u << 1,
    STRONGHOLD_X86_PF = 1u << 2,
    STRONGHOLD_X86_ZF = 1u << 6,
    STRONGHOLD_X86_SF = 1u << 7,
    STRONGHOLD_X86_TF = 1u << 8,
    STRONGHOLD_X86_IF = 1u << 9,
    STRONGHOLD_X86_DF = 1u << 10,
    STRONGHOLD_X86_OF = 1u << 11
};

typedef enum {
    STRONGHOLD_X86_CC_O = 0,
    STRONGHOLD_X86_CC_NO,
    STRONGHOLD_X86_CC_B,
    STRONGHOLD_X86_CC_AE,
    STRONGHOLD_X86_CC_E,
    STRONGHOLD_X86_CC_NE,
    STRONGHOLD_X86_CC_BE,
    STRONGHOLD_X86_CC_A,
    STRONGHOLD_X86_CC_S,
    STRONGHOLD_X86_CC_NS,
    STRONGHOLD_X86_CC_P,
    STRONGHOLD_X86_CC_NP,
    STRONGHOLD_X86_CC_L,
    STRONGHOLD_X86_CC_GE,
    STRONGHOLD_X86_CC_LE,
    STRONGHOLD_X86_CC_G
} StrongholdX86Condition;

/* This is an explicit guest CPU context, not a native PPC register frame.
 * Guest addresses remain 32-bit values and must be resolved via guest_memory. */
typedef struct {
    uint32_t gpr[8];
    uint32_t eip;
    uint32_t eflags;
    double x87[8];
    uint8_t x87_top;
    uint8_t xmm[8][16];
    uint16_t segment[6]; /* ES, CS, SS, DS, FS, GS */
    uint32_t fs_base;
    uint32_t exception_code;
    void *host_context; /* host-only HLE context; never a guest address */
} StrongholdX86CpuState;

void stronghold_x86_cpu_reset(StrongholdX86CpuState *cpu);
bool stronghold_x86_condition(const StrongholdX86CpuState *cpu,
                              StrongholdX86Condition condition);

#endif
