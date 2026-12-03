#ifndef STRONGHOLD_TERRAIN_MESH_H
#define STRONGHOLD_TERRAIN_MESH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_TERRAIN_VERTEX_SIDE = 401,
    STRONGHOLD_TERRAIN_VERTEX_COUNT = 401 * 401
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

#endif
