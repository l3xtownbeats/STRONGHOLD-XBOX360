#include "gm1_registry.h"

#include <string.h>

bool stronghold_gm1_picture_registry_build(
    StrongholdGm1PictureFile *files,
    size_t file_count,
    StrongholdGm1PictureRegistry *registry)
{
    if (registry == NULL)
        return false;
    memset(registry, 0, sizeof(*registry));

    if (files == NULL || file_count == 0u)
        return false;

    uint32_t total = 0u;
    for (size_t i = 0u; i < file_count; ++i) {
        if (files[i].name == NULL || files[i].name[0] == '\0')
            return false;
        if (files[i].entry_count > UINT32_MAX - total)
            return false;
        files[i].first_picture = total;
        total += files[i].entry_count;
    }

    if (total == 0u)
        return false;

    registry->files = files;
    registry->file_count = file_count;
    registry->total_pictures = total;
    return true;
}

bool stronghold_gm1_picture_registry_resolve(
    const StrongholdGm1PictureRegistry *registry,
    uint32_t map_picture_id,
    size_t *file_index,
    uint32_t *entry_index)
{
    if (file_index != NULL)
        *file_index = 0u;
    if (entry_index != NULL)
        *entry_index = 0u;

    if (registry == NULL || registry->files == NULL ||
        registry->file_count == 0u || registry->total_pictures == 0u ||
        map_picture_id == 0u || file_index == NULL || entry_index == NULL)
        return false;

    const uint32_t wanted = map_picture_id - 1u;
    if (wanted >= registry->total_pictures)
        return false;

    /* Upper-bound search handles zero-entry slots without renumbering. */
    size_t low = 0u;
    size_t high = registry->file_count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2u;
        if (registry->files[middle].first_picture <= wanted)
            low = middle + 1u;
        else
            high = middle;
    }
    if (low == 0u)
        return false;

    const size_t candidate = low - 1u;
    const StrongholdGm1PictureFile *file = &registry->files[candidate];
    if (file->entry_count == 0u ||
        wanted < file->first_picture ||
        wanted - file->first_picture >= file->entry_count)
        return false;

    *file_index = candidate;
    *entry_index = wanted - file->first_picture;
    return true;
}
