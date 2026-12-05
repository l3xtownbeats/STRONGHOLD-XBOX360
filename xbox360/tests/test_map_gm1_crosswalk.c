#include "map_gm1_crosswalk.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check(uint16_t global, StrongholdMapGm1Resource resource,
                  uint16_t local)
{
    StrongholdMapGm1Record result = { 0 };
    assert(stronghold_map_gm1_resolve_record(global, &result));
    assert(result.resource == resource);
    assert(result.local_record == local);
    assert(stronghold_map_gm1_resource_name(result.resource) != 0);
}

int main(void)
{
    check(0u, STRONGHOLD_MAP_GM1_LAND8, 0u);
    check(511u, STRONGHOLD_MAP_GM1_LAND8, 511u);
    check(512u, STRONGHOLD_MAP_GM1_CHEVRONS, 0u);
    check(1023u, STRONGHOLD_MAP_GM1_CHEVRONS, 511u);
    check(1024u, STRONGHOLD_MAP_GM1_SEA8, 0u);
    check(2083u, STRONGHOLD_MAP_GM1_SEA8, 1059u);
    check(5717u, STRONGHOLD_MAP_GM1_CLIFFS, 0u);
    check(5765u, STRONGHOLD_MAP_GM1_CLIFFS, 48u);
    check(5838u, STRONGHOLD_MAP_GM1_LAND3, 0u);
    check(6152u, STRONGHOLD_MAP_GM1_LAND3, 314u);
    check(6215u, STRONGHOLD_MAP_GM1_GOODS, 0u);
    check(7246u, STRONGHOLD_MAP_GM1_GOODS, 1031u);

    StrongholdMapGm1Record result = { 0 };
    assert(!stronghold_map_gm1_resolve_record(2084u, &result));
    assert(!stronghold_map_gm1_resolve_record(5716u, &result));
    assert(!stronghold_map_gm1_resolve_record(5766u, &result));
    assert(!stronghold_map_gm1_resolve_record(6214u, &result));
    assert(!stronghold_map_gm1_resolve_record(7247u, &result));
    assert(!stronghold_map_gm1_resolve_record(65535u, &result));
    assert(!stronghold_map_gm1_resolve_record(0u, 0));
    assert(strcmp(stronghold_map_gm1_resource_name(
        STRONGHOLD_MAP_GM1_GOODS), "tile_goods") == 0);
    static const struct {
        StrongholdMapGm1Resource resource;
        const char *filename;
        uint16_t first;
        uint16_t last;
        uint16_t count;
        uint8_t gm1_type;
    } expected[] = {
        { STRONGHOLD_MAP_GM1_LAND8, "tile_land8.gm1", 0u, 511u, 512u, 3u },
        { STRONGHOLD_MAP_GM1_CHEVRONS, "tile_chevrons.gm1", 512u, 1023u, 512u, 5u },
        { STRONGHOLD_MAP_GM1_SEA8, "tile_sea8.gm1", 1024u, 2083u, 1060u, 3u },
        { STRONGHOLD_MAP_GM1_CLIFFS, "tile_cliffs.gm1", 5717u, 5765u, 49u, 5u },
        { STRONGHOLD_MAP_GM1_LAND3, "tile_land3.gm1", 5838u, 6152u, 315u, 3u },
        { STRONGHOLD_MAP_GM1_GOODS, "tile_goods.gm1", 6215u, 7246u, 1032u, 3u }
    };
    for (size_t i = 0u; i < sizeof(expected) / sizeof(expected[0]); ++i) {
        StrongholdMapGm1ResourceInfo info = { 0 };
        assert(stronghold_map_gm1_get_resource_info(expected[i].resource, &info));
        assert(info.resource == expected[i].resource);
        assert(strcmp(info.filename, expected[i].filename) == 0);
        assert(info.global_first == expected[i].first);
        assert(info.global_last == expected[i].last);
        assert(info.record_count == expected[i].count);
        assert(info.gm1_type == expected[i].gm1_type);
        assert((uint32_t)info.global_last - info.global_first + 1u == info.record_count);
    }
    StrongholdMapGm1ResourceInfo invalid_info = { 0 };
    assert(!stronghold_map_gm1_get_resource_info(
        (StrongholdMapGm1Resource)99, &invalid_info));
    assert(stronghold_map_gm1_resource_name(
        (StrongholdMapGm1Resource)99) == 0);

    puts("PASS: audited MAP 1002 -> GM1 global record crosswalk");
    return 0;
}
