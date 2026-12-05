#ifndef STRONGHOLD_PE32_LOADER_H
#define STRONGHOLD_PE32_LOADER_H

#include <stddef.h>

#include "pe32_image.h"
#include "win32_imports.h"

typedef enum {
    STRONGHOLD_PE32_LOAD_READY = 0,
    STRONGHOLD_PE32_LOAD_INVALID,
    STRONGHOLD_PE32_LOAD_MAP_FAILED,
    STRONGHOLD_PE32_LOAD_IMPORTS_FAILED
} StrongholdPe32LoadResult;

/* Reserve and map the PE image, then resolve its imports. If import binding
 * fails, the mapped image and address-space reservation are intentionally
 * retained so the caller can add missing bindings and retry the bind step. */
StrongholdPe32LoadResult stronghold_pe32_load_image(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdGuestMemory *memory,
    StrongholdGuestAddressSpace *address_space,
    const StrongholdWin32ImportTable *bindings,
    StrongholdPe32Image *image,
    size_t *unresolved_index);

/* Collect and resolve the mapped image's complete import directory.
 * Import metadata is bounded by STRONGHOLD_PE32_MAX_IMPORTS and temporary
 * storage is released before return. The binder validates all symbols and
 * IAT slots before changing the first IAT entry. */
StrongholdWin32ImportResult stronghold_pe32_bind_image_imports(
    StrongholdGuestMemory *memory,
    const StrongholdPe32Image *image,
    const StrongholdWin32ImportTable *bindings,
    size_t *unresolved_index);

#endif
