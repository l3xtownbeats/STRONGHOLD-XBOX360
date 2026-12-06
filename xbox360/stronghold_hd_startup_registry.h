#ifndef STRONGHOLD_HD_STARTUP_REGISTRY_H
#define STRONGHOLD_HD_STARTUP_REGISTRY_H
#include <stdbool.h>
#include <stdint.h>
#include "recomp_dispatch.h"
enum {
    STRONGHOLD_HD_PE_ENTRY_POINT_VA = 0x005394D4u,
    STRONGHOLD_HD_SECURITY_COOKIE_VA = 0x00548079u,
    STRONGHOLD_HD_CRT_STARTUP_VA = 0x005392F4u,
    STRONGHOLD_HD_WINMAIN_VA = 0x00530960u,
    STRONGHOLD_HD_STARTUP_SLICE_FUNCTION_COUNT = 4u
};
bool stronghold_hd_register_startup_slice(StrongholdRecompDispatch *dispatch);
#endif
