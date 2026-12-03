#include "map_mesh.h"

#include <stdint.h>

#include "map_projection.h"
#include "map_tiles.h"

static bool map_mesh_layer_valid(const StrongholdMapTileLayer *layer)
{
    return layer != NULL &&
        layer->data != NULL &&
        layer->element_count == STRONGHOLD_MAP_SERIALIZED_TILE_COUNT &&
        (layer->element_width == 1u ||
         layer->element_width == 2u ||
         layer->element_width == 4u);
}

static bool map_mesh_uv_valid(const StrongholdMapTileUv *uv)
{
    if (uv == NULL)
        return false;

    return uv->u0 >= 0.0f && uv->u0 < uv->u1 && uv->u1 <= 1.0f &&
        uv->v0 >= 0.0f && uv->v0 < uv->v1 && uv->v1 <= 1.0f;
}

static bool map_mesh_tile_visible(
    const StrongholdMapPixel *center,
    uint16_t half_tile_width,
    uint16_t half_tile_height,
    const StrongholdMapViewport *viewport)
{
    const int64_t left = (int64_t)center->x - half_tile_width;
    const int64_t right = (int64_t)center->x + half_tile_width;
    const int64_t top = (int64_t)center->y - half_tile_height;
    const int64_t bottom = (int64_t)center->y + half_tile_height;

    return !(right < viewport->left || left > viewport->right ||
             bottom < viewport->top || top > viewport->bottom);
}

static bool map_mesh_resolve_tile(
    const StrongholdMapTileLayer *layer,
    uint32_t serialized_index,
    uint16_t half_tile_width,
    uint16_t half_tile_height,
    int32_t origin_x,
    int32_t origin_y,
    const StrongholdMapViewport *viewport,
    const StrongholdMapTileUv *tile_uvs,
    size_t tile_uv_count,
    uint32_t *tile_id,
    StrongholdMapPixel *center,
    bool *visible)
{
    StrongholdMapTilePosition position;
    if (!stronghold_map_tile_position(serialized_index, &position) ||
        !stronghold_map_tile_layer_get(layer, serialized_index, tile_id) ||
        (uint64_t)*tile_id >= (uint64_t)tile_uv_count ||
        !map_mesh_uv_valid(&tile_uvs[*tile_id]) ||
        !stronghold_map_project_tile(
            position.tile_x, position.tile_y,
            half_tile_width, half_tile_height,
            origin_x, origin_y, center))
        return false;

    *visible = map_mesh_tile_visible(
        center, half_tile_width, half_tile_height, viewport);
    return true;
}

bool stronghold_map_mesh_build(
    const StrongholdMapTileLayer *layer,
    uint16_t half_tile_width,
    uint16_t half_tile_height,
    int32_t origin_x,
    int32_t origin_y,
    const StrongholdMapViewport *viewport,
    const StrongholdMapTileUv *tile_uvs,
    size_t tile_uv_count,
    StrongholdMapMeshVertex *vertices,
    size_t vertex_capacity,
    uint32_t *indices,
    size_t index_capacity,
    StrongholdMapMeshResult *result)
{
    if (result == NULL)
        return false;
    *result = (StrongholdMapMeshResult){0};

    if (!map_mesh_layer_valid(layer) || viewport == NULL ||
        tile_uvs == NULL || tile_uv_count == 0u ||
        vertices == NULL || indices == NULL ||
        half_tile_width == 0u || half_tile_height == 0u ||
        viewport->left > viewport->right ||
        viewport->top > viewport->bottom)
        return false;

    size_t visible_tiles = 0u;
    for (uint32_t tile = 0u;
         tile < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++tile) {
        uint32_t tile_id = 0u;
        StrongholdMapPixel center = {0};
        bool visible = false;
        if (!map_mesh_resolve_tile(
                layer, tile, half_tile_width, half_tile_height,
                origin_x, origin_y, viewport, tile_uvs, tile_uv_count,
                &tile_id, &center, &visible))
            return false;
        if (visible)
            ++visible_tiles;
    }

    if (visible_tiles > SIZE_MAX / 4u ||
        visible_tiles > SIZE_MAX / 6u)
        return false;

    const size_t required_vertices = visible_tiles * 4u;
    const size_t required_indices = visible_tiles * 6u;
    if (required_vertices > UINT32_MAX ||
        required_indices > UINT32_MAX ||
        vertex_capacity < required_vertices ||
        index_capacity < required_indices)
        return false;

    size_t written_tiles = 0u;
    for (uint32_t tile = 0u;
         tile < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++tile) {
        uint32_t tile_id = 0u;
        StrongholdMapPixel center = {0};
        bool visible = false;
        if (!map_mesh_resolve_tile(
                layer, tile, half_tile_width, half_tile_height,
                origin_x, origin_y, viewport, tile_uvs, tile_uv_count,
                &tile_id, &center, &visible))
            return false;
        if (!visible)
            continue;

        const StrongholdMapTileUv *uv = &tile_uvs[tile_id];
        const int64_t left = (int64_t)center.x - half_tile_width;
        const int64_t right = (int64_t)center.x + half_tile_width;
        const int64_t top = (int64_t)center.y - half_tile_height;
        const int64_t bottom = (int64_t)center.y + half_tile_height;
        const size_t vertex_base = written_tiles * 4u;
        const uint32_t index_base = (uint32_t)vertex_base;

        /*
         * Stronghold's world cells are isometric diamonds. Keep one shared
         * four-vertex quad per serialized tile, but place its corners at the
         * diamond extrema instead of drawing an axis-aligned rectangle.
         * UVs retain a consistent top/right/bottom/left winding.
         */
        vertices[vertex_base + 0u] = (StrongholdMapMeshVertex){
            (float)center.x, (float)top, uv->u0, uv->v0
        };
        vertices[vertex_base + 1u] = (StrongholdMapMeshVertex){
            (float)right, (float)center.y, uv->u1, uv->v0
        };
        vertices[vertex_base + 2u] = (StrongholdMapMeshVertex){
            (float)center.x, (float)bottom, uv->u1, uv->v1
        };
        vertices[vertex_base + 3u] = (StrongholdMapMeshVertex){
            (float)left, (float)center.y, uv->u0, uv->v1
        };

        const size_t index_base_offset = written_tiles * 6u;
        indices[index_base_offset + 0u] = index_base + 0u;
        indices[index_base_offset + 1u] = index_base + 1u;
        indices[index_base_offset + 2u] = index_base + 2u;
        indices[index_base_offset + 3u] = index_base + 0u;
        indices[index_base_offset + 4u] = index_base + 2u;
        indices[index_base_offset + 5u] = index_base + 3u;
        ++written_tiles;
    }

    if (written_tiles != visible_tiles)
        return false;

    result->visible_tiles = visible_tiles;
    result->vertex_count = required_vertices;
    result->index_count = required_indices;
    return true;
}
