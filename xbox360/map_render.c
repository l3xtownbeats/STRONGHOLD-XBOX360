#include "map_render.h"
#include "map_projection.h"

static bool tile_visible(
    const StrongholdMapTileLayer *layer,
    uint32_t index,
    uint16_t half_tile_width,
    uint16_t half_tile_height,
    int32_t origin_x,
    int32_t origin_y,
    const StrongholdMapViewport *viewport,
    StrongholdMapPixel *center,
    uint32_t *tile_id,
    bool *visible)
{
    if (visible == NULL)
        return false;
    *visible = false;
    StrongholdMapTilePosition position;
    if (!stronghold_map_tile_position(index, &position) ||
        !stronghold_map_tile_layer_get(layer, index, tile_id) ||
        !stronghold_map_project_tile(
            position.tile_x, position.tile_y,
            half_tile_width, half_tile_height,
            origin_x, origin_y, center))
        return false;

    const int64_t left = (int64_t)center->x - half_tile_width;
    const int64_t right = (int64_t)center->x + half_tile_width;
    const int64_t top = (int64_t)center->y - half_tile_height;
    const int64_t bottom = (int64_t)center->y + half_tile_height;
    *visible = !(right < viewport->left || left > viewport->right ||
                 bottom < viewport->top || top > viewport->bottom);
    return true;
}

bool stronghold_map_build_draw_list(
    const StrongholdMapTileLayer *layer,
    uint16_t half_tile_width,
    uint16_t half_tile_height,
    int32_t origin_x,
    int32_t origin_y,
    const StrongholdMapViewport *viewport,
    StrongholdMapDrawCommand *commands,
    size_t command_capacity,
    size_t *command_count)
{
    if (command_count == NULL)
        return false;
    *command_count = 0u;

    if (layer == NULL || viewport == NULL || commands == NULL ||
        layer->data == NULL ||
        layer->element_count != STRONGHOLD_MAP_SERIALIZED_TILE_COUNT ||
        (layer->element_width != 1u &&
         layer->element_width != 2u &&
         layer->element_width != 4u) ||
        half_tile_width == 0u || half_tile_height == 0u ||
        viewport->left > viewport->right ||
        viewport->top > viewport->bottom)
        return false;

    /* Preflight the complete visible set before touching caller memory. */
    size_t visible_count = 0u;
    for (uint32_t index = 0u;
         index < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++index) {
        StrongholdMapPixel center;
        uint32_t tile_id = 0u;
        bool visible = false;
        if (!tile_visible(layer, index, half_tile_width, half_tile_height,
                          origin_x, origin_y, viewport, &center, &tile_id,
                          &visible))
            return false;
        if (!visible)
            continue;
        ++visible_count;
    }
    if (visible_count > command_capacity)
        return false;

    size_t written = 0u;
    for (uint32_t index = 0u;
         index < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++index) {
        StrongholdMapPixel center;
        uint32_t tile_id = 0u;
        bool visible = false;
        if (!tile_visible(layer, index, half_tile_width, half_tile_height,
                          origin_x, origin_y, viewport, &center, &tile_id,
                          &visible))
            return false;
        if (!visible)
            continue;

        commands[written].center_x = center.x;
        commands[written].center_y = center.y;
        commands[written].serialized_index = index;
        commands[written].tile_id = tile_id;
        ++written;
    }

    *command_count = written;
    return true;
}
