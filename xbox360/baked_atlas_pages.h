#ifndef STRONGHOLD_BAKED_ATLAS_PAGES_H
#define STRONGHOLD_BAKED_ATLAS_PAGES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_BAKED_ATLAS_MAX_PAGES = 16,
    STRONGHOLD_BAKED_ATLAS_PATH_BYTES = 128
};

typedef bool (*StrongholdBakedAtlasPathExists)(const char *path, void *context);

bool stronghold_baked_atlas_path(
    uint32_t page_index,
    char *destination,
    size_t destination_capacity);

/*
 * Page zero must already have loaded successfully. Discovers contiguous
 * numbered pages 001..015 and rejects gaps or a seventeenth page.
 */
bool stronghold_baked_atlas_count_pages(
    StrongholdBakedAtlasPathExists path_exists,
    void *context,
    uint32_t *page_count);

#endif
