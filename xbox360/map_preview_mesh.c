#include "map_preview_mesh.h"

static bool preview_mesh_capacity_valid(size_t vertex_capacity, size_t index_capacity)
{
    return vertex_capacity >= STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT &&
        index_capacity >= STRONGHOLD_MAP_PREVIEW_INDEX_COUNT;
}

bool stronghold_map_preview_mesh_build(
    uint32_t preview_width, uint32_t preview_height,
    uint32_t screen_width, uint32_t screen_height,
    StrongholdMapMeshVertex *vertices, size_t vertex_capacity,
    uint32_t *indices, size_t index_capacity,
    StrongholdMapPreviewMeshResult *result)
{
    if (result == NULL)
        return false;
    *result = (StrongholdMapPreviewMeshResult){0};

    if (preview_width != STRONGHOLD_MAP_PREVIEW_SIDE ||
        preview_height != STRONGHOLD_MAP_PREVIEW_SIDE ||
        screen_width < 64u || screen_height < 64u ||
        screen_width > 4096u || screen_height > 4096u ||
        vertices == NULL || indices == NULL ||
        !preview_mesh_capacity_valid(vertex_capacity, index_capacity))
        return false;

    /* Fit the complete diamond field inside an eight-pixel screen margin. */
    const float half_width_by_x =
        ((float)screen_width - 16.0f) / (2.0f * (float)preview_width);
    const float half_width_by_y =
        ((float)screen_height - 16.0f) / (float)preview_height;
    const float half_tile_width =
        half_width_by_x < half_width_by_y ? half_width_by_x : half_width_by_y;
    const float half_tile_height = half_tile_width * 0.5f;
    const float origin_x = (float)screen_width * 0.5f;
    const float origin_y = (float)screen_height * 0.5f;
    if (half_tile_width <= 0.0f || half_tile_height <= 0.0f)
        return false;

    /* Preflight geometry before modifying caller-owned buffers. */
    for (uint32_t y = 0u; y < preview_height; ++y) {
        for (uint32_t x = 0u; x < preview_width; ++x) {
            const float center_x = origin_x +
                ((float)x - (float)y) * half_tile_width;
            const float center_y = origin_y +
                ((float)x + (float)y - 199.0f) * half_tile_height;
            if (center_x - half_tile_width < 7.0f ||
                center_x + half_tile_width > (float)screen_width - 7.0f ||
                center_y - half_tile_height < 7.0f ||
                center_y + half_tile_height > (float)screen_height - 7.0f)
                return false;
        }
    }

    for (uint32_t y = 0u; y < preview_height; ++y) {
        for (uint32_t x = 0u; x < preview_width; ++x) {
            const uint32_t tile = y * preview_width + x;
            const size_t vertex_base = (size_t)tile * 4u;
            const size_t index_base = (size_t)tile * 6u;
            const float center_x = origin_x +
                ((float)x - (float)y) * half_tile_width;
            const float center_y = origin_y +
                ((float)x + (float)y - 199.0f) * half_tile_height;
            const float u = ((float)x + 0.5f) / (float)preview_width;
            const float v = ((float)y + 0.5f) / (float)preview_height;
            const float left = center_x - half_tile_width;
            const float right = center_x + half_tile_width;
            const float top = center_y - half_tile_height;
            const float bottom = center_y + half_tile_height;

            /* A single source pixel colours the complete isometric diamond. */
            vertices[vertex_base + 0u] = (StrongholdMapMeshVertex){ center_x, top, u, v };
            vertices[vertex_base + 1u] = (StrongholdMapMeshVertex){ right, center_y, u, v };
            vertices[vertex_base + 2u] = (StrongholdMapMeshVertex){ center_x, bottom, u, v };
            vertices[vertex_base + 3u] = (StrongholdMapMeshVertex){ left, center_y, u, v };

            const uint32_t base = tile * 4u;
            indices[index_base + 0u] = base + 0u;
            indices[index_base + 1u] = base + 1u;
            indices[index_base + 2u] = base + 2u;
            indices[index_base + 3u] = base + 0u;
            indices[index_base + 4u] = base + 2u;
            indices[index_base + 5u] = base + 3u;
        }
    }

    result->tile_count = STRONGHOLD_MAP_PREVIEW_TILE_COUNT;
    result->vertex_count = STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT;
    result->index_count = STRONGHOLD_MAP_PREVIEW_INDEX_COUNT;
    result->half_tile_width = half_tile_width;
    result->half_tile_height = half_tile_height;
    return true;
}
