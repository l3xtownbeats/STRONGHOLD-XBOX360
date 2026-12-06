#include "map_gm1_draw_list.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put_u16(uint8_t *data, uint32_t index, uint16_t value)
{
    data[(size_t)index * 2u] = (uint8_t)value;
    data[(size_t)index * 2u + 1u] = (uint8_t)(value >> 8);
}

int main(void)
{
    const size_t bytes = (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 2u;
    uint8_t *layer_data = (uint8_t *)calloc(1u, bytes);
    StrongholdMapGm1DrawCommand *commands =
        (StrongholdMapGm1DrawCommand *)calloc(
            STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, sizeof(*commands));
    assert(layer_data != NULL && commands != NULL);

    /* Fill with a gap ID, then add six known valid records. */
    for (uint32_t i = 0u; i < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++i)
        put_u16(layer_data, i, 3000u);
    put_u16(layer_data, 0u, 0u);
    put_u16(layer_data, 1u, 512u);
    put_u16(layer_data, 2u, 1024u);
    put_u16(layer_data, 3u, 2084u);
    put_u16(layer_data, 4u, 5717u);
    put_u16(layer_data, 5u, 5838u);
    put_u16(layer_data, 6u, 6215u);
    put_u16(layer_data, 7u, 7247u);

    StrongholdMapTileLayer layer = { 0 };
    assert(stronghold_map_tile_layer_init(layer_data, bytes, 2u, &layer));

    StrongholdMapGm1DrawListStats stats = { 0 };
    assert(stronghold_map_build_gm1_draw_list(
        &layer, commands, STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, &stats));
    assert(stats.command_count == 6u);
    assert(stats.unresolved_count ==
           STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 6u);
    assert(stats.resource_counts[STRONGHOLD_MAP_GM1_LAND8] == 1u);
    assert(stats.resource_counts[STRONGHOLD_MAP_GM1_CHEVRONS] == 1u);
    assert(stats.resource_counts[STRONGHOLD_MAP_GM1_SEA8] == 1u);
    assert(stats.resource_counts[STRONGHOLD_MAP_GM1_CLIFFS] == 1u);
    assert(stats.resource_counts[STRONGHOLD_MAP_GM1_LAND3] == 1u);
    assert(stats.resource_counts[STRONGHOLD_MAP_GM1_GOODS] == 1u);

    assert(commands[0].serialized_index == 0u);
    assert(commands[0].resource == STRONGHOLD_MAP_GM1_LAND8);
    assert(commands[0].local_record == 0u);
    assert(commands[1].serialized_index == 1u);
    assert(commands[1].resource == STRONGHOLD_MAP_GM1_CHEVRONS);
    assert(commands[1].local_record == 0u);
    assert(commands[2].resource == STRONGHOLD_MAP_GM1_SEA8);
    assert(commands[2].local_record == 0u);
    assert(commands[3].serialized_index == 4u);
    assert(commands[3].resource == STRONGHOLD_MAP_GM1_CLIFFS);
    assert(commands[4].resource == STRONGHOLD_MAP_GM1_LAND3);
    assert(commands[5].resource == STRONGHOLD_MAP_GM1_GOODS);
    assert(commands[0].tile_x == 0u && commands[0].tile_y == 199u);

    assert(!stronghold_map_build_gm1_draw_list(
        &layer, commands, STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 1u, &stats));
    assert(!stronghold_map_build_gm1_draw_list(&layer, commands, 0u, NULL));

    free(commands);
    free(layer_data);
    puts("PASS: MAP 1002 typed GM1 draw-list resolution and gaps");
    return 0;
}
