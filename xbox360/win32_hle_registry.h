#ifndef STRONGHOLD_WIN32_HLE_REGISTRY_H
#define STRONGHOLD_WIN32_HLE_REGISTRY_H

#include <stddef.h>
#include <stdint.h>

#include "recomp_dispatch.h"
#include "win32_imports.h"

enum {
    STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS = 33,
    STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE = 0xF0000000u,
    STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE = 16u
};

typedef enum {
    STRONGHOLD_WIN32_HLE_REGISTRY_OK = 0,
    STRONGHOLD_WIN32_HLE_REGISTRY_INVALID,
    STRONGHOLD_WIN32_HLE_REGISTRY_CAPACITY,
    STRONGHOLD_WIN32_HLE_REGISTRY_BIND_FAILED
} StrongholdWin32HleRegistryResult;

/* Register implemented Kernel32 and WinMM HLE exports, including clock APIs. Both caller-owned tables
 * must be empty; the synthetic guest stub VA range is dispatch-only and need
 * not be backed by guest memory. */
StrongholdWin32HleRegistryResult stronghold_win32_hle_register_implemented(
    StrongholdWin32ImportTable *imports,
    StrongholdRecompDispatch *dispatch,
    uint32_t guest_stub_base,
    uint32_t guest_stub_stride,
    size_t *registered_count);

#endif
