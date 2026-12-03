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

    for (uint32_t vertex_y = 0u;
         vertex_y < STRONGHOLD_TERRAIN_VERTEX_SIDE; ++vertex_y) {
        for (uint32_t vertex_x = 0u;
             vertex_x < STRONGHOLD_TERRAIN_VERTEX_SIDE; ++vertex_x) {
            const size_t index =
                (size_t)vertex_y * STRONGHOLD_TERRAIN_VERTEX_SIDE + vertex_x;
            StrongholdMapPixel point;
            if (!stronghold_map_project_vertex(
                    (uint16_t)vertex_x, (uint16_t)vertex_y,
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
            vertices[index].u = (uint16_t)((vertex_x * 65535u) / 400u);
            vertices[index].v = (uint16_t)((vertex_y * 65535u) / 400u);
        }
    }
    return true;
}
