#ifndef STRONGHOLD_PE32_LOADER_H
#define STRONGHOLD_PE32_LOADER_H

#include <stddef.h>

#include "pe32_image.h"
#include "win32_imports.h"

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
