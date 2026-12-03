#ifndef STRONGHOLD_MAP_RENDER_H
#define STRONGHOLD_MAP_RENDER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "map_tiles.h"

typedef struct {
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} StrongholdMapViewport;

typedef struct {
    int32_t center_x;
    int32_t center_y;
    uint32_t serialized_index;
    uint32_t tile_id;
} StrongholdMapDrawCommand;

/*
 * Builds a depth-ordered CPU command list for the native Xenos tile pass.
 * Tile IDs remain opaque: this layer does not guess the MAP section semantics
 * or atlas numbering. The caller supplies an already validated 80,400-value
 * layer and resolves each ID against its baked texture set.
 */
bool stronghold_map_build_draw_list(
    const StrongholdMapTileLayer *layer,
    uint16_t half_tile_width,
    uint16_t half_tile_height,
    int32_t origin_x,
    int32_t origin_y,
    const StrongholdMapViewport *viewport,
    StrongholdMapDrawCommand *commands,
    size_t command_capacity,
    size_t *command_count);

#endif
