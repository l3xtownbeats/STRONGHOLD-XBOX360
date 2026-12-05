#include "map_gm1_draw_list.h"

#include <string.h>

bool stronghold_map_build_gm1_draw_list(
    const StrongholdMapTileLayer *layer,
    StrongholdMapGm1DrawCommand *commands,
    size_t command_capacity,
    StrongholdMapGm1DrawListStats *stats)
{
    if (stats == NULL)
        return false;
    memset(stats, 0, sizeof(*stats));

    if (layer == NULL || layer->data == NULL || commands == NULL ||
        layer->element_count != STRONGHOLD_MAP_SERIALIZED_TILE_COUNT ||
        (layer->element_width != 1u &&
         layer->element_width != 2u &&
         layer->element_width != 4u) ||
        command_capacity < layer->element_count)
        return false;

    /* Preflight all positions and reads before modifying caller command memory. */
    for (uint32_t index = 0u; index < layer->element_count; ++index) {
        uint32_t value = 0u;
        StrongholdMapTilePosition position;
        if (!stronghold_map_tile_layer_get(layer, index, &value) ||
            !stronghold_map_tile_position(index, &position))
            return false;
        (void)value;
    }

    for (uint32_t index = 0u; index < layer->element_count; ++index) {
        uint32_t value = 0u;
        StrongholdMapGm1Record record;
        StrongholdMapTilePosition position;
        if (!stronghold_map_tile_layer_get(layer, index, &value) ||
            !stronghold_map_tile_position(index, &position))
            return false;

        if (value > UINT16_MAX ||
            !stronghold_map_gm1_resolve_record((uint16_t)value, &record)) {
            ++stats->unresolved_count;
            continue;
        }

        StrongholdMapGm1DrawCommand *const command =
            &commands[stats->command_count++];
        command->tile_x = position.tile_x;
        command->tile_y = position.tile_y;
        command->global_record = (uint16_t)value;
        command->local_record = record.local_record;
        command->resource = record.resource;
        command->serialized_index = index;
        ++stats->resource_counts[record.resource];
    }

    return true;
}
