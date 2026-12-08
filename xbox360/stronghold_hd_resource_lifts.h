#ifndef STRONGHOLD_HD_RESOURCE_LIFTS_H
#define STRONGHOLD_HD_RESOURCE_LIFTS_H

#include "recomp_cpu.h"

/* Stronghold HD guest resource/handle table, exact PE32 image only.
 * These experimental lifts require cpu->win32_hle_context to point at an
 * initialized StrongholdWin32HleContext with CloseHandle/SetStdHandle adapters
 * configured. They are intentionally not part of the production XEX target. */
void stronghold_hd_lift_005357E1(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_00535878(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_00535F06(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_00535945(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_005425D3(StrongholdX86CpuState *cpu);
void stronghold_hd_lift_005428A0(StrongholdX86CpuState *cpu);

#endif
