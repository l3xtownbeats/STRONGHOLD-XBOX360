#include "map_gm1_placement.h"

#include <string.h>

bool stronghold_map_gm1_place_bound_part(
    const StrongholdMapGm1DrawCommand *command,
    const StrongholdMapGm1Binding *binding,
    const StrongholdGm1TileCollection *collection,
    const StrongholdGm1EntryInfo *entry,
    StrongholdMapGm1PlacedPart *placed)
{
    if (command == NULL || binding == NULL || entry == NULL || placed == NULL ||
        entry->width == 0u || entry->height == 0u)
        return false;

    StrongholdMapGm1PlacedPart result;
    memset(&result, 0, sizeof(result));
    result.tile_x = command->tile_x;
    result.tile_y = command->tile_y;
    result.width = entry->width;
    result.height = entry->height;
    result.serialized_index = command->serialized_index;
    result.kind = binding->kind;
    result.collection_index = binding->collection_index;
    result.part_index = binding->part_index;
    result.image_index = binding->image_index;

    if (binding->kind == STRONGHOLD_GM1_BINDING_TILE_COLLECTION_PART) {
        if (collection == NULL || collection->width == 0u ||
            collection->height == 0u || binding->part_index >= collection->part_count ||
            collection->first_entry > UINT32_MAX - binding->part_index ||
            command->local_record != collection->first_entry + binding->part_index ||
            entry->data_type != 3u || entry->part != binding->part_index ||
            entry->parts != collection->part_count)
            return false;

        const uint32_t origin_x = (uint32_t)entry->offset_x +
                                  (uint32_t)entry->horizontal_offset;
        if (origin_x < collection->origin_x ||
            (uint32_t)entry->offset_y < collection->origin_y)
            return false;
        result.local_x = origin_x - collection->origin_x;
        result.local_y = (uint32_t)entry->offset_y - collection->origin_y;
        if (result.local_x > collection->width ||
            result.width > collection->width - result.local_x ||
            result.local_y > collection->height ||
            result.height > collection->height - result.local_y)
            return false;
    } else if (binding->kind == STRONGHOLD_GM1_BINDING_IMAGE) {
        if (entry->data_type != 5u ||
            binding->image_index != command->local_record)
            return false;
        result.local_x = entry->offset_x;
        result.local_y = entry->offset_y;
    } else {
        return false;
    }

    *placed = result;
    return true;
}
