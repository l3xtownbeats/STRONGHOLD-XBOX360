#include "map_rts_facts.h"

#include <string.h>

static bool supported_map_size(uint16_t map_size)
{
    return map_size == 160u || map_size == 200u ||
        map_size == 300u || map_size == 400u;
}

bool stronghold_map_rts_facts_init(
    StrongholdMapRtsFacts *facts, uint32_t section_id,
    const uint8_t *decoded_section, size_t decoded_size, uint16_t map_size)
{
    if (facts == NULL)
        return false;
    memset(facts, 0, sizeof(*facts));
    if (section_id != STRONGHOLD_MAP_RTS_HEIGHT_SECTION_ID ||
        !supported_map_size(map_size) ||
        !stronghold_map_tile_layer_init(
            decoded_section, decoded_size, 1u, &facts->terrain_height))
        return false;
    facts->map_size = map_size;
    facts->ready = true;
    return true;
}

bool stronghold_map_rts_facts_query(
    void *context, uint16_t tile_x, uint16_t tile_y,
    StrongholdRtsCellFacts *facts)
{
    StrongholdMapRtsFacts *map = (StrongholdMapRtsFacts *)context;
    if (facts != NULL)
        *facts = (StrongholdRtsCellFacts){0};
    if (map == NULL || facts == NULL || !map->ready)
        return false;

    uint32_t serialized_index = 0u;
    uint32_t height = 0u;
    if (!stronghold_map_tile_index_from_xy_for_size(
            tile_x, tile_y, map->map_size, &serialized_index) ||
        !stronghold_map_tile_layer_get(
            &map->terrain_height, serialized_index, &height))
        return false;

    facts->terrain_height = (uint16_t)height;
    facts->known_mask = STRONGHOLD_RTS_CELL_FACT_TERRAIN_HEIGHT;
    return true;
}
