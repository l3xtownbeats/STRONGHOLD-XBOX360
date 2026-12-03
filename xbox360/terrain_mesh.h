#ifndef STRONGHOLD_TERRAIN_MESH_H
#define STRONGHOLD_TERRAIN_MESH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_TERRAIN_VERTEX_SIDE = 401,
    STRONGHOLD_TERRAIN_VERTEX_COUNT = 401 * 401,
    STRONGHOLD_TERRAIN_INDEX_COUNT = 80400 * 6
};

typedef struct {
    int32_t x;
    int32_t y;
    int32_t z;
    uint16_t u;
    uint16_t v;
} StrongholdTerrainVertex;

/*
 * Converts an already-decoded 401x401 height field to Xenos-ready CPU
 * vertices. MAP section IDs and height semantics are deliberately outside
 * this function; the caller must pass validated gameplay heights.
 */
bool stronghold_terrain_build_vertices(
    const uint16_t *heights,
    size_t height_count,
    uint16_t half_tile_width,
    uint16_t half_tile_height,
    uint16_t vertical_scale,
    int32_t origin_x,
    int32_t origin_y,
    StrongholdTerrainVertex *vertices,
    size_t vertex_capacity);

/*
 * Builds one indexed triangle list for the 80,400 active MAP cells.
 * Every cell references four corners in the shared 401x401 vertex grid;
 * no per-cell vertex duplication or frame-time allocation is performed.
 */
bool stronghold_terrain_build_indices(
    uint32_t *indices,
    size_t index_capacity,
    size_t *index_count);

#endif
