#ifndef STRONGHOLD_MAP_GM1_SCENE_H
#define STRONGHOLD_MAP_GM1_SCENE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "map_gm1_placement.h"
#include "map_tiles.h"

/* Stable CPU scene record. Coordinates are the audited 401x401 MAP lattice,
 * not pixels, world elevation, or a guessed camera projection. */
typedef struct {
    uint16_t tile_x;
    uint16_t tile_y;
    uint16_t lattice_x;
    uint16_t lattice_y;
    uint32_t source_x;
    uint32_t source_y;
    uint32_t source_width;
    uint32_t source_height;
    uint32_t serialized_index;
    uint32_t collection_index;
    uint32_t part_index;
    uint32_t image_index;
    StrongholdGm1BindingKind kind;
} StrongholdMapGm1ScenePart;

/* Convert already validated payload rectangles into MAP-lattice scene records.
 * Input order is retained exactly; duplicate or descending source indices fail. */
bool stronghold_map_build_gm1_scene(
    const StrongholdMapGm1PlacedPart *placed,
    size_t placed_count,
    StrongholdMapGm1ScenePart *scene,
    size_t scene_capacity);

#endif
