#include "terrain_mesh.h"

#include <limits.h>

#include "map_tiles.h"

_Static_assert(
    STRONGHOLD_TERRAIN_VERTEX_COUNT == 401u * 401u,
    "Stronghold terrain grid must remain 401x401");
_Static_assert(
    STRONGHOLD_MAP_SERIALIZED_TILE_COUNT == 2u * 200u * 201u,
    "serialized diamond must contain 80,400 cells");

/*
 * Convert a validated 401x401 height field to CPU terrain vertices.
 * The projection domain is a regular 0..400 lattice, so its extrema are at
 * the four corners. Check those extrema once rather than calling the generic
 * projection function 160,801 times in a separate validation pass.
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
    size_t vertex_capacity)
{
    if (heights == 0 || vertices == 0 ||
        height_count != STRONGHOLD_TERRAIN_VERTEX_COUNT ||
        vertex_capacity < STRONGHOLD_TERRAIN_VERTEX_COUNT ||
        half_tile_width == 0u || half_tile_height == 0u ||
        vertical_scale == 0u)
        return false;

    const int64_t min_x =
        (int64_t)origin_x - 400ll * (int64_t)half_tile_width;
    const int64_t max_x =
        (int64_t)origin_x + 400ll * (int64_t)half_tile_width;
    const int64_t min_y = (int64_t)origin_y;
    const int64_t max_y =
        (int64_t)origin_y + 800ll * (int64_t)half_tile_height;
    if (min_x < INT32_MIN || max_x > INT32_MAX ||
        min_y < INT32_MIN || max_y > INT32_MAX)
        return false;

    uint16_t maximum_height = 0u;
    for (size_t i = 0u; i < STRONGHOLD_TERRAIN_VERTEX_COUNT; ++i) {
        if (heights[i] > maximum_height)
            maximum_height = heights[i];
    }
    if ((uint64_t)maximum_height * (uint64_t)vertical_scale > INT32_MAX)
        return false;

    /* Shared exact 0..65535 axis coordinates; avoid 321,602 divisions. */
    uint16_t axis_uv[STRONGHOLD_TERRAIN_VERTEX_SIDE];
    for (uint32_t axis = 0u; axis < STRONGHOLD_TERRAIN_VERTEX_SIDE; ++axis)
        axis_uv[axis] = (uint16_t)((axis * 65535u) / 400u);

    for (uint32_t vertex_y = 0u;
         vertex_y < STRONGHOLD_TERRAIN_VERTEX_SIDE; ++vertex_y) {
        for (uint32_t vertex_x = 0u;
             vertex_x < STRONGHOLD_TERRAIN_VERTEX_SIDE; ++vertex_x) {
            const size_t index =
                (size_t)vertex_y * STRONGHOLD_TERRAIN_VERTEX_SIDE + vertex_x;
            const int64_t projected_x = (int64_t)origin_x +
                ((int32_t)vertex_x - (int32_t)vertex_y) *
                    (int64_t)half_tile_width;
            const int64_t projected_y = (int64_t)origin_y +
                ((int32_t)vertex_x + (int32_t)vertex_y) *
                    (int64_t)half_tile_height;

            vertices[index].x = (int32_t)projected_x;
            vertices[index].y = (int32_t)projected_y;
            vertices[index].z =
                (int32_t)((uint64_t)heights[index] * vertical_scale);
            vertices[index].u = axis_uv[vertex_x];
            vertices[index].v = axis_uv[vertex_y];
        }
    }
    return true;
}

/*
 * Build the diamond in its serialized row order. This is equivalent to
 * stronghold_map_tile_position for every item, but visits the 400 known rows
 * directly instead of doing a binary row search for each of 80,400 tiles.
 * The formulas guarantee every referenced vertex is inside the 401x401 grid.
 */
bool stronghold_terrain_build_indices(
    uint32_t *indices,
    size_t index_capacity,
    size_t *index_count)
{
    if (index_count == 0)
        return false;
    *index_count = 0u;
    if (indices == 0 || index_capacity < STRONGHOLD_TERRAIN_INDEX_COUNT)
        return false;

    size_t written = 0u;
    for (uint32_t row = 0u; row < STRONGHOLD_MAP_TILE_SIDE; ++row) {
        const uint32_t row_in_half = row < 200u ? row : 399u - row;
        const uint32_t row_length = 2u * (row_in_half + 1u);
        const uint32_t center_offset = row < 200u ? 199u - row : row - 200u;

        for (uint32_t column = 0u; column < row_length; ++column) {
            const uint32_t x = row;
            const uint32_t y = column + center_offset;
            const uint32_t top_left =
                y * STRONGHOLD_TERRAIN_VERTEX_SIDE + x;
            const uint32_t top_right = top_left + 1u;
            const uint32_t bottom_left =
                top_left + STRONGHOLD_TERRAIN_VERTEX_SIDE;
            const uint32_t bottom_right = bottom_left + 1u;

            indices[written++] = top_left;
            indices[written++] = top_right;
            indices[written++] = bottom_right;
            indices[written++] = top_left;
            indices[written++] = bottom_right;
            indices[written++] = bottom_left;
        }
    }

    if (written != STRONGHOLD_TERRAIN_INDEX_COUNT)
        return false;
    *index_count = written;
    return true;
}
