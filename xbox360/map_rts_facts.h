#ifndef STRONGHOLD_MAP_RTS_FACTS_H
#define STRONGHOLD_MAP_RTS_FACTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "map_tiles.h"
#include "rts_world.h"

enum { STRONGHOLD_MAP_RTS_HEIGHT_SECTION_ID = 1045 };

/* Uses the current centred-square map-origin candidate; keep diagnostic-only
 * until real mission corner/edge samples validate that coordinate model. */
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
