#ifndef STRONGHOLD_MAP_RTS_FACTS_H
#define STRONGHOLD_MAP_RTS_FACTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "map_tiles.h"
#include "rts_world.h"

enum { STRONGHOLD_MAP_RTS_HEIGHT_SECTION_ID = 1045 };

/*
 * Uses the section-1050 centred map window described by the published
 * Sourcehold coordinate model. This provider still supplies only height;
 * it does not imply that passability, occupancy or ownership are known.
 */
typedef struct {
    StrongholdMapTileLayer terrain_height;
    uint16_t map_size;
    bool ready;
} StrongholdMapRtsFacts;

bool stronghold_map_rts_facts_init(
    StrongholdMapRtsFacts *facts, uint32_t section_id,
    const uint8_t *decoded_section, size_t decoded_size, uint16_t map_size);

bool stronghold_map_rts_facts_query(
    void *context, uint16_t tile_x, uint16_t tile_y,
    StrongholdRtsCellFacts *facts);

#endif
