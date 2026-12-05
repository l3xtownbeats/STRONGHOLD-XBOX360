#ifndef STRONGHOLD_HD_LIFTS_H
#define STRONGHOLD_HD_LIFTS_H

#include "recomp_cpu.h"

/* Hand-verified translation of Stronghold HD Stronghold.exe VA 0x0045A3D0.
 * Exact original bytes: 8B C1 C3 (mov eax, ecx; ret).
 * This function is not present in the production XEX target yet. */
void stronghold_hd_lift_00401000(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_0045A3D0(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_0045A5E0(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_0045A5F0(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_00459F10(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_0045A000(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_00401040(StrongholdX86CpuState *cpu);

void stronghold_hd_lift_0045B110(StrongholdX86CpuState *cpu);

void stronghold_hd_lift_0045B140(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_0046B2B0(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_0046B2D0(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_0046B450(StrongholdX86CpuState *cpu);

void stronghold_hd_lift_0054AAC5(StrongholdX86CpuState *cpu);

/* Verified WinMM callback from Stronghold HD VA 0x00467F70 (RET 0x14). */
void stronghold_hd_lift_004664A0(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_0041E890(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_00467360(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_00467F70(StrongholdX86CpuState *cpu);

void stronghold_hd_lift_00548970(StrongholdX86CpuState *cpu);

void stronghold_hd_lift_0045AB10(StrongholdX86CpuState *cpu);

void stronghold_hd_lift_0045AB50(StrongholdX86CpuState *cpu);

#endif
