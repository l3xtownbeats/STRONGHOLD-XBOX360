#ifndef STRONGHOLD_TITLE_DATA_PATH_H
#define STRONGHOLD_TITLE_DATA_PATH_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Normalize slash direction and map the port's legacy game:/data root onto
 * the user-facing GameData folder in the JTAG package.
 *
 * Example:
 *   game:/data/gm/tile_land8.gm1 -> game:\\GameData\\gm\\tile_land8.gm1
 *
 * Paths already under game:/GameData are preserved. Other title-relative
 * paths are normalized but not rewritten.
 */
bool stronghold_platform_normalize_title_path(
    const char *source,
    char *destination,
    size_t destination_capacity);

#endif
