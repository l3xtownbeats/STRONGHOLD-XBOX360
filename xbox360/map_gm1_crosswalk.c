#include "map_gm1_crosswalk.h"

typedef struct {
    uint16_t first;
    uint16_t last;
    const char *name;
} MapGm1Range;

/* Exact cumulative record ranges from docs/GM1_RESOURCE_REGISTRY_2001.csv:
 * tile_land8 0..511; tile_chevrons 512..1023; tile_sea8 1024..2083;
 * tile_cliffs 5717..5765; tile_land3 5838..6152; tile_goods 6215..7246.
 * Gaps are intentional: intervening resources are not MAP-1002 targets. */
static const MapGm1Range ranges[STRONGHOLD_MAP_GM1_RESOURCE_COUNT] = {
    { 0u, 511u, "tile_land8" },
    { 512u, 1023u, "tile_chevrons" },
    { 1024u, 2083u, "tile_sea8" },
    { 5717u, 5765u, "tile_cliffs" },
    { 5838u, 6152u, "tile_land3" },
    { 6215u, 7246u, "tile_goods" }
};

bool stronghold_map_gm1_resolve_record(
    uint16_t global_record, StrongholdMapGm1Record *resolved)
{
    if (resolved == 0)
        return false;

    for (uint32_t i = 0u; i < STRONGHOLD_MAP_GM1_RESOURCE_COUNT; ++i) {
        if (global_record >= ranges[i].first &&
            global_record <= ranges[i].last) {
            resolved->resource = (StrongholdMapGm1Resource)i;
            resolved->local_record =
                (uint16_t)(global_record - ranges[i].first);
            return true;
        }
    }
    return false;
}

const char *stronghold_map_gm1_resource_name(
    StrongholdMapGm1Resource resource)
{
    if ((uint32_t)resource >= STRONGHOLD_MAP_GM1_RESOURCE_COUNT)
        return 0;
    return ranges[resource].name;
}
