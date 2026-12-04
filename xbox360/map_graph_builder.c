#include "map_graph_builder.h"

#include <stddef.h>

enum { MAP_GRAPH_NEIGHBOUR_COUNT = 4u };
#define MAP_GRAPH_NO_NODE UINT32_MAX

static uint32_t find_neighbour(
    const StrongholdMapTilePosition *position,
    int32_t delta_x,
    int32_t delta_y,
    const uint32_t *coordinate_to_node)
{
    const int32_t x = (int32_t)position->tile_x + delta_x;
    const int32_t y = (int32_t)position->tile_y + delta_y;
    if (x < 0 || y < 0 ||
        x >= STRONGHOLD_MAP_TILE_SIDE || y >= STRONGHOLD_MAP_TILE_SIDE)
        return MAP_GRAPH_NO_NODE;
    const uint32_t key =
        (uint32_t)y * STRONGHOLD_MAP_TILE_SIDE + (uint32_t)x;
    return coordinate_to_node[key];
}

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
    StrongholdPathGraph *graph)
{
    if (required_edge_count != NULL)
        *required_edge_count = 0u;
    if (graph != NULL)
        *graph = (StrongholdPathGraph){ 0 };

    if (tile_costs == NULL ||
        tile_cost_count != STRONGHOLD_MAP_SERIALIZED_TILE_COUNT ||
        coordinate_to_node == NULL || edge_offsets == NULL ||
        edge_targets == NULL || required_edge_count == NULL || graph == NULL)
        return STRONGHOLD_MAP_GRAPH_BUILD_INVALID_ARGUMENT;
    if (coordinate_capacity < STRONGHOLD_MAP_GRAPH_COORDINATE_SLOTS ||
        edge_offset_capacity < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT + 1u)
        return STRONGHOLD_MAP_GRAPH_BUILD_WORKSPACE_TOO_SMALL;

    for (uint32_t key = 0u;
         key < STRONGHOLD_MAP_GRAPH_COORDINATE_SLOTS; ++key)
        coordinate_to_node[key] = MAP_GRAPH_NO_NODE;

    for (uint32_t node = 0u;
         node < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++node) {
        StrongholdMapTilePosition position;
        if (!stronghold_map_tile_position(node, &position))
            return STRONGHOLD_MAP_GRAPH_BUILD_INVALID_TILE_DOMAIN;
        const uint32_t key =
            (uint32_t)position.tile_y * STRONGHOLD_MAP_TILE_SIDE +
            (uint32_t)position.tile_x;
        if (key >= STRONGHOLD_MAP_GRAPH_COORDINATE_SLOTS ||
            coordinate_to_node[key] != MAP_GRAPH_NO_NODE)
            return STRONGHOLD_MAP_GRAPH_BUILD_INVALID_TILE_DOMAIN;
        coordinate_to_node[key] = node;
    }

    static const int32_t neighbour_x[MAP_GRAPH_NEIGHBOUR_COUNT] = {
        -1, 1, 0, 0
    };
    static const int32_t neighbour_y[MAP_GRAPH_NEIGHBOUR_COUNT] = {
        0, 0, -1, 1
    };

    uint32_t edge_count = 0u;
    edge_offsets[0] = 0u;
    for (uint32_t node = 0u;
         node < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++node) {
        StrongholdMapTilePosition position;
        if (!stronghold_map_tile_position(node, &position))
            return STRONGHOLD_MAP_GRAPH_BUILD_INVALID_TILE_DOMAIN;
        uint32_t count = 0u;
        for (uint32_t direction = 0u;
             direction < MAP_GRAPH_NEIGHBOUR_COUNT; ++direction) {
            if (find_neighbour(
                    &position, neighbour_x[direction], neighbour_y[direction],
                    coordinate_to_node) != MAP_GRAPH_NO_NODE)
                ++count;
        }
        if (edge_count > UINT32_MAX - count)
            return STRONGHOLD_MAP_GRAPH_BUILD_EDGE_OVERFLOW;
        edge_count += count;
        edge_offsets[node + 1u] = edge_count;
    }

    *required_edge_count = edge_count;
    if (edge_count > edge_target_capacity)
        return STRONGHOLD_MAP_GRAPH_BUILD_WORKSPACE_TOO_SMALL;

    for (uint32_t node = 0u;
         node < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++node) {
        StrongholdMapTilePosition position;
        if (!stronghold_map_tile_position(node, &position))
            return STRONGHOLD_MAP_GRAPH_BUILD_INVALID_TILE_DOMAIN;
        uint32_t cursor = edge_offsets[node];
        for (uint32_t direction = 0u;
             direction < MAP_GRAPH_NEIGHBOUR_COUNT; ++direction) {
            const uint32_t neighbour = find_neighbour(
                &position, neighbour_x[direction], neighbour_y[direction],
                coordinate_to_node);
            if (neighbour != MAP_GRAPH_NO_NODE)
                edge_targets[cursor++] = neighbour;
        }
        if (cursor != edge_offsets[node + 1u])
            return STRONGHOLD_MAP_GRAPH_BUILD_INVALID_TILE_DOMAIN;
    }

    *graph = (StrongholdPathGraph){
        .node_count = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT,
        .edge_count = edge_count,
        .edge_offsets = edge_offsets,
        .edge_targets = edge_targets,
        .node_costs = tile_costs
    };
    if (!stronghold_path_graph_validate(graph)) {
        *graph = (StrongholdPathGraph){ 0 };
        return STRONGHOLD_MAP_GRAPH_BUILD_INVALID_GRAPH;
    }
    return STRONGHOLD_MAP_GRAPH_BUILD_OK;
}
