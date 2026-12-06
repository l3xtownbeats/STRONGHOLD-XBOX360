#ifndef STRONGHOLD_X87_H
#define STRONGHOLD_X87_H

#include <stdbool.h>
#include <stdint.h>

#include "recomp_cpu.h"

/* Deterministic raw-80 x87 state helpers. Guest memory is always accessed
 * through CPU.memory; no host pointer is derived from a guest virtual address. */
void stronghold_x87_reset(StrongholdX86CpuState *cpu);
bool stronghold_x87_fld_m32(StrongholdX86CpuState *cpu, uint32_t guest_va);
bool stronghold_x87_fld_m64(StrongholdX86CpuState *cpu, uint32_t guest_va);
bool stronghold_x87_fld_m80(StrongholdX86CpuState *cpu, uint32_t guest_va);
bool stronghold_x87_fild_m16(StrongholdX86CpuState *cpu, uint32_t guest_va);
bool stronghold_x87_fild_m32(StrongholdX86CpuState *cpu, uint32_t guest_va);
bool stronghold_x87_fild_m64(StrongholdX86CpuState *cpu, uint32_t guest_va);
bool stronghold_x87_fst_m32(StrongholdX86CpuState *cpu, uint32_t guest_va,
                            bool pop);
bool stronghold_x87_fst_m64(StrongholdX86CpuState *cpu, uint32_t guest_va,
                            bool pop);
bool stronghold_x87_fst_m80(StrongholdX86CpuState *cpu, uint32_t guest_va,
                            bool pop);
bool stronghold_x87_fistp_m16(StrongholdX86CpuState *cpu, uint32_t guest_va);
bool stronghold_x87_fistp_m32(StrongholdX86CpuState *cpu, uint32_t guest_va);
bool stronghold_x87_fistp_m64(StrongholdX86CpuState *cpu, uint32_t guest_va);
bool stronghold_x87_fld_st(StrongholdX86CpuState *cpu, uint32_t index);
bool stronghold_x87_fst_st(StrongholdX86CpuState *cpu, uint32_t index,
                           bool pop);
bool stronghold_x87_fxch(StrongholdX86CpuState *cpu, uint32_t index);
bool stronghold_x87_fchs(StrongholdX86CpuState *cpu);
bool stronghold_x87_fabs(StrongholdX86CpuState *cpu);
bool stronghold_x87_fld1(StrongholdX86CpuState *cpu);
bool stronghold_x87_fldz(StrongholdX86CpuState *cpu);
bool stronghold_x87_fldcw(StrongholdX86CpuState *cpu, uint32_t guest_va);
bool stronghold_x87_fnstcw(StrongholdX86CpuState *cpu, uint32_t guest_va);
bool stronghold_x87_fnstsw(StrongholdX86CpuState *cpu, uint32_t guest_va);
uint16_t stronghold_x87_status_word(const StrongholdX86CpuState *cpu);
uint16_t stronghold_x87_control_word(const StrongholdX86CpuState *cpu);
uint16_t stronghold_x87_fnstsw_ax(StrongholdX86CpuState *cpu);

bool stronghold_x87_fcom_st(StrongholdX86CpuState *cpu, uint32_t index,
                            unsigned pop_count, bool quiet);
bool stronghold_x87_fcom_m32(StrongholdX86CpuState *cpu, uint32_t guest_va,
                             unsigned pop_count, bool quiet);
bool stronghold_x87_fcom_m64(StrongholdX86CpuState *cpu, uint32_t guest_va,
                             unsigned pop_count, bool quiet);
bool stronghold_x87_fcompp(StrongholdX86CpuState *cpu, bool quiet);
void stronghold_x87_fnclex(StrongholdX86CpuState *cpu);

enum {
    STRONGHOLD_X87_OP_ADD = 0,
    STRONGHOLD_X87_OP_SUB,
    STRONGHOLD_X87_OP_SUBR,
    STRONGHOLD_X87_OP_MUL,
    STRONGHOLD_X87_OP_DIV,
    STRONGHOLD_X87_OP_DIVR
};

bool stronghold_x87_arith_st(
    StrongholdX86CpuState *cpu, uint32_t dest_index, uint32_t src_index,
    unsigned op, bool pop);
bool stronghold_x87_arith_m32(
    StrongholdX86CpuState *cpu, uint32_t guest_va, unsigned op);
bool stronghold_x87_arith_m64(
    StrongholdX86CpuState *cpu, uint32_t guest_va, unsigned op);
/* Signed integer memory arithmetic (x87 FIMUL/FIADD/FISUB/FIDIV family). */
bool stronghold_x87_fiarith_m32(
    StrongholdX86CpuState *cpu, uint32_t guest_va, unsigned op);
bool stronghold_x87_fsqrt(StrongholdX86CpuState *cpu);
bool stronghold_x87_fimul_m32(StrongholdX86CpuState *cpu, uint32_t guest_va);
bool stronghold_x87_fsin(StrongholdX86CpuState *cpu);
bool stronghold_x87_fcos(StrongholdX86CpuState *cpu);
bool stronghold_x87_fptan(StrongholdX86CpuState *cpu);
bool stronghold_x87_fpatan(StrongholdX86CpuState *cpu);
bool stronghold_x87_fprem1(StrongholdX86CpuState *cpu);
bool stronghold_x87_fldpi(StrongholdX86CpuState *cpu);

#endif
