#ifndef STRONGHOLD_WIN32_HLE_REGISTRY_H
#define STRONGHOLD_WIN32_HLE_REGISTRY_H

#include <stddef.h>
#include <stdint.h>

#include "recomp_dispatch.h"
#include "win32_imports.h"

enum {
    STRONGHOLD_WIN32_HLE_NAMED_EXPORTS = 224,
    STRONGHOLD_WIN32_HLE_ORDINAL_EXPORTS = 5,
    STRONGHOLD_WIN32_HLE_RAISE_EXCEPTION_INDEX = 215,
    STRONGHOLD_WIN32_HLE_RTL_UNWIND_INDEX = 216,
    STRONGHOLD_WIN32_HLE_FLS_ALLOC_INDEX = 220,
    STRONGHOLD_WIN32_HLE_FLS_FREE_INDEX = 221,
    STRONGHOLD_WIN32_HLE_FLS_GET_VALUE_INDEX = 222,
    STRONGHOLD_WIN32_HLE_FLS_SET_VALUE_INDEX = 223,
    STRONGHOLD_WIN32_HLE_DDRAW_CREATE_INDEX = 130,
    STRONGHOLD_WIN32_HLE_COINITIALIZE_INDEX = 144,
    STRONGHOLD_WIN32_HLE_COCREATEINSTANCE_INDEX = 145,
    STRONGHOLD_WIN32_HLE_MSS32_FIRST_INDEX = 146,
    STRONGHOLD_WIN32_HLE_MSS32_WAVEOUTOPEN_INDEX = 149,
    STRONGHOLD_WIN32_HLE_BINK_FIRST_INDEX = 180,
    STRONGHOLD_WIN32_HLE_BINK_OPEN_INDEX = 183,
    STRONGHOLD_WIN32_HLE_BINK_SET_VOLUME_INDEX = 184,
    STRONGHOLD_WIN32_HLE_COMDLG_GETOPEN_INDEX = 191,
    STRONGHOLD_WIN32_HLE_ADVAPI_REGOPEN_INDEX = 193,
    STRONGHOLD_WIN32_HLE_SHELL_EXECUTE_INDEX = 196,
    STRONGHOLD_WIN32_HLE_OLE_COUNINITIALIZE_INDEX = 197,
    STRONGHOLD_WIN32_HLE_SHFOLDER_GETPATH_INDEX = 198,
    STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS =
        STRONGHOLD_WIN32_HLE_NAMED_EXPORTS +
        STRONGHOLD_WIN32_HLE_ORDINAL_EXPORTS,
    STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE = 0xF0000000u,
    STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE = 16u,
    STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE = 0x00010000u,
    STRONGHOLD_WIN32_HLE_SYNTHETIC_EXPORT_RVA = 0x00001000u,
    STRONGHOLD_WIN32_HLE_SYNTHETIC_STUB_RVA = 0x00008000u,
    STRONGHOLD_WIN32_HLE_SYNTHETIC_STUB_STRIDE = 16u,
    STRONGHOLD_WIN32_HLE_SYNTHETIC_MAX_EXPORTS = STRONGHOLD_WIN32_HLE_NAMED_EXPORTS + 10
};

typedef enum {
    STRONGHOLD_WIN32_HLE_REGISTRY_OK = 0,
    STRONGHOLD_WIN32_HLE_REGISTRY_INVALID,
    STRONGHOLD_WIN32_HLE_REGISTRY_CAPACITY,
    STRONGHOLD_WIN32_HLE_REGISTRY_BIND_FAILED
} StrongholdWin32HleRegistryResult;

/* Register the implemented non-clock Win32 HLE exports, including explicit offline network failure adapters. Timing APIs are bound by clock_hle. Both caller-owned tables
 * must be empty; the synthetic guest stub VA range is dispatch-only and need
 * not be backed by guest memory. */
size_t stronghold_win32_hle_implemented_export_count(void);

/* Build a guest-readable PE32/DLL export image for one HLE module. Every
 * exported function receives a dispatch VA inside the image; names are sorted
 * for the original game's binary-search export walker. */
StrongholdWin32HleRegistryResult stronghold_win32_hle_build_synthetic_module(
    StrongholdGuestMemory *memory,
    StrongholdRecompDispatch *dispatch,
    const char *module_name,
    uint32_t guest_image_base,
    StrongholdPe32Image *image);

StrongholdWin32HleRegistryResult stronghold_win32_hle_register_implemented(
    StrongholdWin32ImportTable *imports,
    StrongholdRecompDispatch *dispatch,
    uint32_t guest_stub_base,
    uint32_t guest_stub_stride,
    size_t *registered_count);

#endif
