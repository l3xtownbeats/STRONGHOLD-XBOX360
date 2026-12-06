#ifndef STRONGHOLD_MAP_GM1_TERRAIN_ATLAS_H
#define STRONGHOLD_MAP_GM1_TERRAIN_ATLAS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "map_mesh.h"
#include "map_gm1_crosswalk.h"

enum {
    STRONGHOLD_MAP_GM1_ATLAS_COLUMNS = 32,
    STRONGHOLD_MAP_GM1_ATLAS_TILE_WIDTH = 30,
    STRONGHOLD_MAP_GM1_ATLAS_TILE_HEIGHT = 16
};

typedef struct {
    uint32_t width;
    uint32_t height;
    size_t rgba_bytes;
    uint8_t *rgba;
    size_t uv_count;
    StrongholdMapTileUv *uv_by_global_record;
    uint32_t type3_tile_records;
    uint32_t type5_overlay_records;
} StrongholdMapGm1TerrainAtlas;

/*
 * Builds one point-sampled atlas from the 30x16 RGB555 base diamonds in all
 * Type-3 GM1 banks. Each global MAP record receives a UV rectangle. Type-5
 * GM1 records (chevrons/cliffs) are validated and deliberately mapped to the
 * transparent atlas slot; they require a separate, variable-size sprite pass.
 *
 * The input buffers remain caller-owned. The returned RGBA and UV arrays are
 * owned by the output structure and released with the matching free function.
 */
bool stronghold_map_gm1_terrain_atlas_build(
    const uint8_t *const resource_files[STRONGHOLD_MAP_GM1_RESOURCE_COUNT],
    const size_t resource_sizes[STRONGHOLD_MAP_GM1_RESOURCE_COUNT],
    StrongholdMapGm1TerrainAtlas *atlas);

void stronghold_map_gm1_terrain_atlas_free(
    StrongholdMapGm1TerrainAtlas *atlas);

#endif
