#include "map_gm1_crosswalk.h"

#include <stddef.h>

static const StrongholdMapGm1ResourceInfo resources[STRONGHOLD_MAP_GM1_RESOURCE_COUNT] = {
    { STRONGHOLD_MAP_GM1_LAND8, "tile_land8", "tile_land8.gm1", 0u, 511u, 512u, 3u },
    { STRONGHOLD_MAP_GM1_CHEVRONS, "tile_chevrons", "tile_chevrons.gm1", 512u, 1023u, 512u, 5u },
    { STRONGHOLD_MAP_GM1_SEA8, "tile_sea8", "tile_sea8.gm1", 1024u, 2083u, 1060u, 3u },
    { STRONGHOLD_MAP_GM1_CLIFFS, "tile_cliffs", "tile_cliffs.gm1", 5717u, 5765u, 49u, 5u },
    { STRONGHOLD_MAP_GM1_LAND3, "tile_land3", "tile_land3.gm1", 5838u, 6152u, 315u, 3u },
    { STRONGHOLD_MAP_GM1_GOODS, "tile_goods", "tile_goods.gm1", 6215u, 7246u, 1032u, 3u }
};

bool stronghold_map_gm1_get_resource_info(
    StrongholdMapGm1Resource resource,
    StrongholdMapGm1ResourceInfo *info)
{
    if (info == NULL || (uint32_t)resource >= STRONGHOLD_MAP_GM1_RESOURCE_COUNT)
        return false;
    *info = resources[(uint32_t)resource];
    return true;
}

bool stronghold_map_gm1_resolve_record(
    uint16_t global_record, StrongholdMapGm1Record *resolved)
{
    if (resolved == NULL)
        return false;

    for (uint32_t i = 0u; i < STRONGHOLD_MAP_GM1_RESOURCE_COUNT; ++i) {
        const StrongholdMapGm1ResourceInfo *const info = &resources[i];
        if (global_record >= info->global_first &&
            global_record <= info->global_last) {
            resolved->resource = info->resource;
            resolved->local_record =
                (uint16_t)(global_record - info->global_first);
            return resolved->local_record < info->record_count;
        }
    }
    return false;
}

const char *stronghold_map_gm1_resource_name(
    StrongholdMapGm1Resource resource)
{
    StrongholdMapGm1ResourceInfo info;
    return stronghold_map_gm1_get_resource_info(resource, &info) ? info.name : NULL;
}
