#include "terrain_mesh.h"

#include <limits.h>

#include "map_projection.h"

bool stronghold_terrain_build_vertices(
    const uint16_t *heights,
    size_t height_count,
    uint16_t half_tile_width,
    uint16_t half_tile_height,
    uint16_t vertical_scale,
    int32_t origin_x,
    int32_t origin_y,
    StrongholdTerrainVertex *vertices,
    size_t vertex_capacity)
{
    if (heights == NULL || vertices == NULL ||
        height_count != STRONGHOLD_TERRAIN_VERTEX_COUNT ||
        vertex_capacity < STRONGHOLD_TERRAIN_VERTEX_COUNT ||
        half_tile_width == 0u || half_tile_height == 0u ||
        vertical_scale == 0u)
        return false;

    for (uint32_t row = 0u; row < STRONGHOLD_TERRAIN_VERTEX_SIDE; ++row) {
        for (uint32_t column = 0u;
             column < STRONGHOLD_TERRAIN_VERTEX_SIDE; ++column) {
            const size_t index =
                (size_t)row * STRONGHOLD_TERRAIN_VERTEX_SIDE + column;
            StrongholdMapPixel point;
            if (!stronghold_map_project_tile(
                    (uint16_t)column, (uint16_t)row,
                    half_tile_width, half_tile_height,
                    origin_x, origin_y, &point))
                return false;

            const uint64_t z =
                (uint64_t)heights[index] * (uint64_t)vertical_scale;
            if (z > INT32_MAX)
                return false;

            vertices[index].x = point.x;
            vertices[index].y = point.y;
            vertices[index].z = (int32_t)z;
            vertices[index].u = (uint16_t)((column * 65535u) / 400u);
            vertices[index].v = (uint16_t)((row * 65535u) / 400u);
        }
    }
    return true;
}
