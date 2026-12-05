#ifndef STRONGHOLD_MAP_GM1_DRAW_LIST_H
#define STRONGHOLD_MAP_GM1_DRAW_LIST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "map_gm1_crosswalk.h"
#include "map_tiles.h"

typedef struct {
    uint16_t tile_x;
    uint16_t tile_y;
    uint16_t global_record;
    uint16_t local_record;
    StrongholdMapGm1Resource resource;
    uint32_t serialized_index;
} StrongholdMapGm1DrawCommand;

typedef struct {
    size_t command_count;
    uint32_t unresolved_count;
    uint32_t resource_counts[STRONGHOLD_MAP_GM1_RESOURCE_COUNT];
} StrongholdMapGm1DrawListStats;

/*
 * Resolve the MAP 1002 record stream into typed GM1 draw commands.
 * Commands retain source serialization order (the established painter order).
 * IDs outside the six audited ranges are counted and skipped, never clamped.
 * This is a resource/coordinate binding stage, not full terrain semantics.
 */
bool stronghold_map_build_gm1_draw_list(
    const StrongholdMapTileLayer *layer,
    StrongholdMapGm1DrawCommand *commands,
    size_t command_capacity,
    StrongholdMapGm1DrawListStats *stats);

#endif
