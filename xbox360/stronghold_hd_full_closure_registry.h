#ifndef STRONGHOLD_HD_FULL_CLOSURE_REGISTRY_H
#define STRONGHOLD_HD_FULL_CLOSURE_REGISTRY_H

#include <stdbool.h>
#include <stdint.h>

#include "win32_hle_runtime.h"

uint32_t stronghold_hd_full_closure_function_count(void);

bool stronghold_hd_register_full_closure(
    StrongholdWin32HleRuntime *runtime);

#endif
