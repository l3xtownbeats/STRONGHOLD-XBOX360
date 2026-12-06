#include "stronghold_hd_startup_registry.h"
void L_005394D4(StrongholdX86CpuState *cpu);
void L_00548079(StrongholdX86CpuState *cpu);
void L_005392F4(StrongholdX86CpuState *cpu);
void L_00530960(StrongholdX86CpuState *cpu);
typedef struct { uint32_t guest_va; StrongholdRecompFunction function; } StartupFn;
static const StartupFn startup[] = {
    { STRONGHOLD_HD_PE_ENTRY_POINT_VA, L_005394D4 },
    { STRONGHOLD_HD_SECURITY_COOKIE_VA, L_00548079 },
    { STRONGHOLD_HD_CRT_STARTUP_VA, L_005392F4 },
    { STRONGHOLD_HD_WINMAIN_VA, L_00530960 }
};
bool stronghold_hd_register_startup_slice(StrongholdRecompDispatch *d) {
    if (!d || d->count > d->capacity || (d->capacity && !d->entries)) return false;
    const size_t initial = d->count;
    for (size_t i = 0; i < sizeof(startup) / sizeof(startup[0]); ++i) {
        if (stronghold_recomp_bind(d, startup[i].guest_va, startup[i].function)
            != STRONGHOLD_RECOMP_DISPATCH_OK) {
            while (d->count > initial) {
                const size_t added = d->count - initial - 1u;
                (void)stronghold_recomp_unbind(d, startup[added].guest_va);
            }
            return false;
        }
    }
    return d->count == initial + STRONGHOLD_HD_STARTUP_SLICE_FUNCTION_COUNT;
}
