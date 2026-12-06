#include "map_gm1_binding.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    const StrongholdGm1TileCollection land8[] = {
        { 0u, 3u, 10u, 10u, 0u, 0u, 0u, NULL },
        { 3u, 2u, 10u, 10u, 0u, 0u, 0u, NULL }
    };
    const StrongholdGm1TileCollection sea8[] = {
        { 0u, 2u, 10u, 10u, 0u, 0u, 0u, NULL }
    };
    const StrongholdGm1TileCollection land3[] = {
        { 0u, 4u, 10u, 10u, 0u, 0u, 0u, NULL }
    };
    const StrongholdGm1TileCollection goods[] = {
        { 0u, 2u, 10u, 10u, 0u, 0u, 0u, NULL }
    };

    StrongholdMapGm1ResourceBank banks[STRONGHOLD_MAP_GM1_RESOURCE_COUNT] = { 0 };
    banks[STRONGHOLD_MAP_GM1_LAND8] =
        (StrongholdMapGm1ResourceBank){ 3u, 5u, 2u, land8 };
    banks[STRONGHOLD_MAP_GM1_CHEVRONS] =
        (StrongholdMapGm1ResourceBank){ 5u, 7u, 0u, NULL };
    banks[STRONGHOLD_MAP_GM1_SEA8] =
        (StrongholdMapGm1ResourceBank){ 3u, 2u, 1u, sea8 };
    banks[STRONGHOLD_MAP_GM1_CLIFFS] =
        (StrongholdMapGm1ResourceBank){ 5u, 3u, 0u, NULL };
    banks[STRONGHOLD_MAP_GM1_LAND3] =
        (StrongholdMapGm1ResourceBank){ 3u, 4u, 1u, land3 };
    banks[STRONGHOLD_MAP_GM1_GOODS] =
        (StrongholdMapGm1ResourceBank){ 3u, 2u, 1u, goods };

    StrongholdMapGm1DrawCommand commands[6] = { 0 };
    commands[0].resource = STRONGHOLD_MAP_GM1_LAND8;
    commands[0].local_record = 4u;
    commands[1].resource = STRONGHOLD_MAP_GM1_CHEVRONS;
    commands[1].local_record = 6u;
    commands[2].resource = STRONGHOLD_MAP_GM1_SEA8;
    commands[2].local_record = 1u;
    commands[3].resource = STRONGHOLD_MAP_GM1_CLIFFS;
    commands[3].local_record = 2u;
    commands[4].resource = STRONGHOLD_MAP_GM1_LAND3;
    commands[4].local_record = 0u;
    commands[5].resource = STRONGHOLD_MAP_GM1_GOODS;
    commands[5].local_record = 1u;

    StrongholdMapGm1Binding bindings[6];
    memset(bindings, 0xA5, sizeof(bindings));
    assert(stronghold_map_bind_gm1_draw_commands(
        commands, 6u, banks, bindings, 6u));

    assert(bindings[0].kind == STRONGHOLD_GM1_BINDING_TILE_COLLECTION_PART);
    assert(bindings[0].collection_index == 1u && bindings[0].part_index == 1u);
    assert(bindings[1].kind == STRONGHOLD_GM1_BINDING_IMAGE);
    assert(bindings[1].image_index == 6u);
    assert(bindings[2].collection_index == 0u && bindings[2].part_index == 1u);
    assert(bindings[3].kind == STRONGHOLD_GM1_BINDING_IMAGE);
    assert(bindings[3].image_index == 2u);
    assert(bindings[4].collection_index == 0u && bindings[4].part_index == 0u);
    assert(bindings[5].collection_index == 0u && bindings[5].part_index == 1u);

    StrongholdMapGm1Binding unchanged[6];
    memset(unchanged, 0x5A, sizeof(unchanged));
    StrongholdMapGm1Binding before[6];
    memcpy(before, unchanged, sizeof(before));
    commands[0].local_record = 5u;
    assert(!stronghold_map_bind_gm1_draw_commands(
        commands, 6u, banks, unchanged, 6u));
    assert(memcmp(unchanged, before, sizeof(before)) == 0);

    commands[0].local_record = 4u;
    StrongholdMapGm1ResourceBank malformed[STRONGHOLD_MAP_GM1_RESOURCE_COUNT];
    memcpy(malformed, banks, sizeof(banks));
    const StrongholdGm1TileCollection broken[] = {
        { 0u, 2u, 10u, 10u, 0u, 0u, 0u, NULL },
        { 3u, 2u, 10u, 10u, 0u, 0u, 0u, NULL }
    };
    malformed[STRONGHOLD_MAP_GM1_LAND8].collections = broken;
    assert(!stronghold_map_bind_gm1_draw_commands(
        commands, 6u, malformed, unchanged, 6u));
    assert(!stronghold_map_bind_gm1_draw_commands(
        commands, 6u, banks, unchanged, 5u));

    puts("PASS: MAP GM1 draw-command to decoded collection/image binding");
    return 0;
}
