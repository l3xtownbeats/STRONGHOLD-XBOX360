#include "terrain_mesh.h"
#include <limits.h>
#include "map_projection.h"
#include "map_tiles.h"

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

    /*
     * Validate the complete field before writing. A bad height near the end
     * of a MAP must not leave a partially updated GPU vertex buffer.
     */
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
        }
    }

    for (uint32_t vertex_y = 0u;
         vertex_y < STRONGHOLD_TERRAIN_VERTEX_SIDE; ++vertex_y) {
        for (uint32_t vertex_x = 0u;
             vertex_x < STRONGHOLD_TERRAIN_VERTEX_SIDE; ++vertex_x) {
            const size_t index =
                (size_t)vertex_y * STRONGHOLD_TERRAIN_VERTEX_SIDE + vertex_x;
            StrongholdMapPixel point;
            (void)stronghold_map_project_vertex(
                (uint16_t)vertex_x, (uint16_t)vertex_y,
                half_tile_width, half_tile_height,
                origin_x, origin_y, &point);
            const uint64_t z =
                (uint64_t)heights[index] * (uint64_t)vertical_scale;
            vertices[index].x = point.x;
            vertices[index].y = point.y;
            vertices[index].z = (int32_t)z;
            vertices[index].u = (uint16_t)((vertex_x * 65535u) / 400u);
            vertices[index].v = (uint16_t)((vertex_y * 65535u) / 400u);
        }
    }
    return true;
}

bool stronghold_terrain_build_indices(
    uint32_t *indices,
    size_t index_capacity,
    size_t *index_count)
{
    if (index_count == NULL)
        return false;
    *index_count = 0u;
    if (indices == NULL ||
        index_capacity < STRONGHOLD_TERRAIN_INDEX_COUNT)
        return false;

    /*
     * Preflight the complete diamond before touching the caller's index
     * buffer. A malformed position therefore cannot leave a partial mesh
     * that a later GPU upload might mistake for a complete one.
     */
    for (uint32_t tile = 0u;
         tile < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++tile) {
        StrongholdMapTilePosition position;
        if (!stronghold_map_tile_position(tile, &position) ||
            position.tile_x >= 400u || position.tile_y >= 400u)
            return false;
    }

    size_t written = 0u;
    for (uint32_t tile = 0u;
         tile < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++tile) {
        StrongholdMapTilePosition position;
        if (!stronghold_map_tile_position(tile, &position) ||
            position.tile_x >= 400u || position.tile_y >= 400u)
            return false;

        const uint32_t x = position.tile_x;
        const uint32_t y = position.tile_y;
        const uint32_t top_left =
            y * STRONGHOLD_TERRAIN_VERTEX_SIDE + x;
        const uint32_t top_right = top_left + 1u;
        const uint32_t bottom_left =
            top_left + STRONGHOLD_TERRAIN_VERTEX_SIDE;
        const uint32_t bottom_right = bottom_left + 1u;

        if (bottom_right >= STRONGHOLD_TERRAIN_VERTEX_COUNT)
            return false;

        /* Two consistently wound triangles; neighbouring cells share corners. */
        indices[written++] = top_left;
        indices[written++] = top_right;
        indices[written++] = bottom_right;
        indices[written++] = top_left;
        indices[written++] = bottom_right;
        indices[written++] = bottom_left;
    }

    if (written != STRONGHOLD_TERRAIN_INDEX_COUNT)
        return false;
    *index_count = written;
    return true;
}
