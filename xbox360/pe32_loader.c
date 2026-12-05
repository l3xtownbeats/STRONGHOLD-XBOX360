#include "pe32_loader.h"

#include <stdint.h>
#include <stdlib.h>

StrongholdWin32ImportResult stronghold_pe32_bind_image_imports(
    StrongholdGuestMemory *memory,
    const StrongholdPe32Image *image,
    const StrongholdWin32ImportTable *bindings,
    size_t *unresolved_index)
{
    if (unresolved_index != NULL)
        *unresolved_index = SIZE_MAX;
    if (memory == NULL || image == NULL || bindings == NULL ||
        memory->bytes == NULL ||
        !stronghold_guest_memory_contains(
            memory, image->image_base, image->size_of_image) ||
        bindings->count > bindings->capacity ||
        (bindings->capacity != 0u && bindings->bindings == NULL))
        return STRONGHOLD_WIN32_IMPORT_INVALID;

    size_t import_count = 0u;
    if (!stronghold_pe32_collect_imports(
            memory, image, NULL, 0u, &import_count))
        return STRONGHOLD_WIN32_IMPORT_INVALID;
    if (import_count > STRONGHOLD_PE32_MAX_IMPORTS)
        return STRONGHOLD_WIN32_IMPORT_FULL;
    if (import_count == 0u)
        return STRONGHOLD_WIN32_IMPORT_OK;

    StrongholdPe32Import *const imports =
        (StrongholdPe32Import *)calloc(import_count, sizeof(*imports));
    if (imports == NULL)
        return STRONGHOLD_WIN32_IMPORT_MEMORY_ERROR;

    size_t collected = 0u;
    if (!stronghold_pe32_collect_imports(
            memory, image, imports, import_count, &collected) ||
        collected != import_count) {
        free(imports);
        return STRONGHOLD_WIN32_IMPORT_INVALID;
    }

    const StrongholdWin32ImportResult result =
        stronghold_win32_bind_pe_imports(
            memory, imports, import_count, bindings, unresolved_index);
    free(imports);
    return result;
}

StrongholdPe32LoadResult stronghold_pe32_load_image(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdGuestMemory *memory,
    StrongholdGuestAddressSpace *address_space,
    const StrongholdWin32ImportTable *bindings,
    StrongholdPe32Image *image,
    size_t *unresolved_index)
{
    if (unresolved_index != NULL)
        *unresolved_index = SIZE_MAX;
    if (file_data == NULL || memory == NULL || address_space == NULL ||
        bindings == NULL || image == NULL)
        return STRONGHOLD_PE32_LOAD_INVALID;

    if (!stronghold_pe32_map_image_reserved(
            file_data, file_size, memory, address_space, image))
        return STRONGHOLD_PE32_LOAD_MAP_FAILED;

    const StrongholdWin32ImportResult imports_result =
        stronghold_pe32_bind_image_imports(
            memory, image, bindings, unresolved_index);
    return imports_result == STRONGHOLD_WIN32_IMPORT_OK
        ? STRONGHOLD_PE32_LOAD_READY
        : STRONGHOLD_PE32_LOAD_IMPORTS_FAILED;
}
