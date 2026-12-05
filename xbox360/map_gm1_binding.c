#include "map_gm1_binding.h"

#include <string.h>

enum {
    GM1_TYPE_TILE = 3,
    GM1_TYPE_MISC1 = 5
};

static bool validate_tile_collections(const StrongholdMapGm1ResourceBank *bank)
{
    if (bank->collection_count == 0u || bank->collections == NULL)
        return false;

    uint32_t next_entry = 0u;
    for (uint32_t i = 0u; i < bank->collection_count; ++i) {
        const StrongholdGm1TileCollection *collection = &bank->collections[i];
        if (collection->first_entry != next_entry ||
            collection->part_count == 0u ||
            collection->part_count > bank->entry_count - next_entry)
            return false;
        next_entry += collection->part_count;
    }
    return next_entry == bank->entry_count;
}

static bool resolve_binding(
    const StrongholdMapGm1DrawCommand *command,
    const StrongholdMapGm1ResourceBank banks[STRONGHOLD_MAP_GM1_RESOURCE_COUNT],
    StrongholdMapGm1Binding *binding)
{
    if ((uint32_t)command->resource >= STRONGHOLD_MAP_GM1_RESOURCE_COUNT)
        return false;

    const StrongholdMapGm1ResourceBank *bank = &banks[command->resource];
    memset(binding, 0, sizeof(*binding));

    if (bank->entry_count == 0u || command->local_record >= bank->entry_count)
        return false;

    if (bank->data_type == GM1_TYPE_MISC1) {
        if (bank->collection_count != 0u || bank->collections != NULL)
            return false;
        binding->kind = STRONGHOLD_GM1_BINDING_IMAGE;
        binding->image_index = command->local_record;
        return true;
    }

    if (bank->data_type != GM1_TYPE_TILE ||
        !validate_tile_collections(bank))
        return false;

    for (uint32_t i = 0u; i < bank->collection_count; ++i) {
        const StrongholdGm1TileCollection *collection = &bank->collections[i];
        const uint32_t end_entry = collection->first_entry + collection->part_count;
        if ((uint32_t)command->local_record >= collection->first_entry &&
            (uint32_t)command->local_record < end_entry) {
            binding->kind = STRONGHOLD_GM1_BINDING_TILE_COLLECTION_PART;
            binding->collection_index = i;
            binding->part_index =
                (uint32_t)command->local_record - collection->first_entry;
            return true;
        }
    }

    return false;
}

bool stronghold_map_bind_gm1_draw_commands(
    const StrongholdMapGm1DrawCommand *commands,
    size_t command_count,
    const StrongholdMapGm1ResourceBank banks[STRONGHOLD_MAP_GM1_RESOURCE_COUNT],
    StrongholdMapGm1Binding *bindings,
    size_t binding_capacity)
{
    if (banks == NULL || binding_capacity < command_count ||
        (command_count != 0u && (commands == NULL || bindings == NULL)))
        return false;

    /* Preflight guarantees no partial caller-visible output on bad metadata. */
    for (size_t i = 0u; i < command_count; ++i) {
        StrongholdMapGm1Binding candidate;
        if (!resolve_binding(&commands[i], banks, &candidate))
            return false;
    }

    for (size_t i = 0u; i < command_count; ++i) {
        if (!resolve_binding(&commands[i], banks, &bindings[i]))
            return false;
    }
    return true;
}
