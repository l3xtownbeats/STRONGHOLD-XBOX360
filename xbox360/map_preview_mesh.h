#ifndef STRONGHOLD_MAP_PREVIEW_MESH_H
#define STRONGHOLD_MAP_PREVIEW_MESH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "map_mesh.h"

enum {
    STRONGHOLD_MAP_PREVIEW_SIDE = 200,
    STRONGHOLD_MAP_PREVIEW_TILE_COUNT = 200 * 200,
    STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT = STRONGHOLD_MAP_PREVIEW_TILE_COUNT * 4,
    STRONGHOLD_MAP_PREVIEW_INDEX_COUNT = STRONGHOLD_MAP_PREVIEW_TILE_COUNT * 6
};

typedef struct {
    uint32_t tile_count;
    uint32_t vertex_count;
    uint32_t index_count;
    float half_tile_width;
    float half_tile_height;
} StrongholdMapPreviewMeshResult;

/* Build a point-sampled isometric diamond mesh from the original 200x200 MAP preview. */
bool stronghold_map_preview_mesh_build(
    uint32_t preview_width, uint32_t preview_height,
    uint32_t screen_width, uint32_t screen_height,
    StrongholdMapMeshVertex *vertices, size_t vertex_capacity,
    uint32_t *indices, size_t index_capacity,
    StrongholdMapPreviewMeshResult *result);

#endif
