#include "baked_atlas_pages.h"

#include <stdio.h>

bool stronghold_baked_atlas_path(
    uint32_t page_index,
    char *destination,
    size_t destination_capacity)
{
    if (destination == NULL || destination_capacity == 0u)
        return false;

    destination[0] = '\0';
    if (page_index >= STRONGHOLD_BAKED_ATLAS_MAX_PAGES)
        return false;

    const int written = page_index == 0u
        ? snprintf(destination, destination_capacity,
                   "game:/data/bake/tile_land8-atlas.shbe")
        : snprintf(destination, destination_capacity,
                   "game:/data/bake/tile_land8-atlas-%03u.shbe",
                   (unsigned)page_index);

    if (written < 0 || (size_t)written >= destination_capacity) {
        destination[0] = '\0';
        return false;
    }
    return true;
}

bool stronghold_baked_atlas_count_pages(
    StrongholdBakedAtlasPathExists path_exists,
    void *context,
    uint32_t *page_count)
{
    if (page_count == NULL)
        return false;
    *page_count = 0u;
    if (path_exists == NULL)
        return false;

    uint32_t count = 1u; /* Page zero was already loaded by the caller. */
    bool gap_seen = false;
    char path[STRONGHOLD_BAKED_ATLAS_PATH_BYTES];

    for (uint32_t page = 1u;
         page < STRONGHOLD_BAKED_ATLAS_MAX_PAGES;
         ++page) {
        if (!stronghold_baked_atlas_path(page, path, sizeof(path)))
            return false;

        const bool present = path_exists(path, context);
        if (!present) {
            gap_seen = true;
            continue;
        }

        /* Page 16 would make 17 total pages including page zero. */
        if (gap_seen || page == STRONGHOLD_BAKED_ATLAS_MAX_PAGES)
            return false;
        ++count;
    }

    /*
     * The runtime supports pages 000..015. Detect page 016 explicitly so a
     * truncated 16-page load cannot silently ignore an unexpected 17th page.
     * Page 016 is intentionally outside stronghold_baked_atlas_path().
     */
    if (snprintf(path, sizeof(path),
                 "game:/data/bake/tile_land8-atlas-%03u.shbe",
                 (unsigned)STRONGHOLD_BAKED_ATLAS_MAX_PAGES) < 0)
        return false;
    if (path_exists(path, context))
        return false;

    *page_count = count;
    return true;
}
