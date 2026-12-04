#ifndef STRONGHOLD_MAP_GRAPH_BUILDER_H
#define STRONGHOLD_MAP_GRAPH_BUILDER_H

#include <stdint.h>

#include "graph_pathfinder.h"
#include "map_tiles.h"

enum {
    STRONGHOLD_MAP_GRAPH_COORDINATE_SLOTS =
        STRONGHOLD_MAP_TILE_SIDE * STRONGHOLD_MAP_TILE_SIDE,
    STRONGHOLD_MAP_GRAPH_MAX_EDGES =
        STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 4u
};

typedef enum {
    STRONGHOLD_MAP_GRAPH_BUILD_OK = 0,
    STRONGHOLD_MAP_GRAPH_BUILD_INVALID_ARGUMENT,
    STRONGHOLD_MAP_GRAPH_BUILD_WORKSPACE_TOO_SMALL,
    STRONGHOLD_MAP_GRAPH_BUILD_INVALID_TILE_DOMAIN,
    STRONGHOLD_MAP_GRAPH_BUILD_EDGE_OVERFLOW,
    STRONGHOLD_MAP_GRAPH_BUILD_INVALID_GRAPH
} StrongholdMapGraphBuildStatus;

/*
 * Builds geometric tile adjacency only: +/- tile_x and +/- tile_y are the four
 * shared diamond edges in the Sourcehold-verified tile coordinate domain.
 * tile_costs come from a separate semantics-validated gameplay layer. Zero is
 * impassable; this routine does not interpret MAP section IDs or passability.
 *
 * Caller owns every buffer. coordinate_to_node needs 400*400 entries,
 * edge_offsets needs node_count+1 entries, edge_targets needs the returned
 * required_edge_count entries. No heap allocation or I/O is performed.
 */
StrongholdMapGraphBuildStatus stronghold_map_graph_build(
    const uint8_t *tile_costs,
    uint32_t tile_cost_count,
    uint32_t *coordinate_to_node,
    uint32_t coordinate_capacity,
    uint32_t *edge_offsets,
    uint32_t edge_offset_capacity,
    uint32_t *edge_targets,
    uint32_t edge_target_capacity,
    uint32_t *required_edge_count,
    StrongholdPathGraph *graph);

#endif
