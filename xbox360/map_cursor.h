#ifndef STRONGHOLD_MAP_CURSOR_H
#define STRONGHOLD_MAP_CURSOR_H

#include <stdbool.h>
#include <stdint.h>

#include "map_tiles.h"

/*
 * Picks a serialized Stronghold MAP tile from a screen-space cursor position.
 * map_origin_screen_* must already include the current camera translation.
 * The inverse uses only integer arithmetic and the same affine transform as
 * stronghold_map_project_tile().
 */
bool stronghold_map_pick_tile(
    int32_t screen_x,
    int32_t screen_y,
    uint16_t half_tile_width,
    uint16_t half_tile_height,
    int32_t map_origin_screen_x,
    int32_t map_origin_screen_y,
    uint32_t *serialized_index,
    StrongholdMapTilePosition *position);

#endif
