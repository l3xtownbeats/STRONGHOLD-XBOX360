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
    assert(stronghold_map_gm1_resource_name(
        (StrongholdMapGm1Resource)99) == 0);

    puts("PASS: audited MAP 1002 -> GM1 global record crosswalk");
    return 0;
}
