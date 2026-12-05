#ifndef STRONGHOLD_MAP_CURSOR_BRIDGE_H
#define STRONGHOLD_MAP_CURSOR_BRIDGE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t tile_x;
    uint16_t tile_y;
    uint32_t serialized_index;
} StrongholdMapCursorHit;

/*
 * Convert a screen-space pointer into a validated Stronghold 400x400 map tile.
 * scroll_x/y are explicit pixel offsets added to the pointer before inversion;
 * origin_x/y and half-tile dimensions use the same units as map_projection.
 * Returns false outside the isometric diamond field or outside the map.
 */
bool stronghold_map_cursor_to_tile(
    int32_t screen_x, int32_t screen_y,
    int32_t scroll_x, int32_t scroll_y,
    int32_t origin_x, int32_t origin_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    StrongholdMapCursorHit *hit);

#endif
