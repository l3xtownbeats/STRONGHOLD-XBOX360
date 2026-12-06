#include "stronghold_hd_full_closure_registry.h"

#include "closure_safe_list.h"

#define STRONGHOLD_HD_DECLARE_LIFTED(va) \
    void L_##va(StrongholdX86CpuState *cpu);
LIFTED_FUNCS(STRONGHOLD_HD_DECLARE_LIFTED)
#undef STRONGHOLD_HD_DECLARE_LIFTED

#define STRONGHOLD_HD_COUNT_ONE(va) + 1
enum {
    STRONGHOLD_HD_FULL_CLOSURE_COUNT =
        0 LIFTED_FUNCS(STRONGHOLD_HD_COUNT_ONE)
};
#undef STRONGHOLD_HD_COUNT_ONE

#define STRONGHOLD_HD_VA(va) STRONGHOLD_HD_VA_I(va)
#define STRONGHOLD_HD_VA_I(va) 0x##va##u

uint32_t stronghold_hd_full_closure_function_count(void)
{
    return (uint32_t)STRONGHOLD_HD_FULL_CLOSURE_COUNT;
}

bool stronghold_hd_register_full_closure(
    StrongholdWin32HleRuntime *runtime)
{
    if (runtime == NULL)
        return false;

#define STRONGHOLD_HD_REGISTER_ONE(va) \
    do { \
        if (stronghold_win32_hle_runtime_register_guest_function( \
                runtime, STRONGHOLD_HD_VA(va), L_##va) != \
            STRONGHOLD_RECOMP_DISPATCH_OK) \
            return false; \
    } while (0);

    LIFTED_FUNCS(STRONGHOLD_HD_REGISTER_ONE);

#undef STRONGHOLD_HD_REGISTER_ONE

    return true;
}
