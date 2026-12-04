#include "map_graph_builder.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static bool graph_has_edge(const StrongholdPathGraph *graph,
                           uint32_t from, uint32_t to)
{
    for (uint32_t edge = graph->edge_offsets[from];
         edge < graph->edge_offsets[from + 1u]; ++edge) {
        if (graph->edge_targets[edge] == to)
            return true;
    }
    return false;
}

int main(void)
{
    const uint32_t coordinate_count = STRONGHOLD_MAP_GRAPH_COORDINATE_SLOTS;
    const uint32_t node_count = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT;
    const uint32_t max_edges = STRONGHOLD_MAP_GRAPH_MAX_EDGES;
    uint32_t *coordinate_to_node =
        (uint32_t *)malloc((size_t)coordinate_count * sizeof(uint32_t));
    uint32_t *edge_offsets =
        (uint32_t *)malloc((size_t)(node_count + 1u) * sizeof(uint32_t));
    uint32_t *edge_targets =
        (uint32_t *)malloc((size_t)max_edges * sizeof(uint32_t));
    uint8_t *tile_costs = (uint8_t *)malloc((size_t)node_count);
    uint32_t *distance = (uint32_t *)malloc((size_t)node_count * sizeof(uint32_t));
    uint32_t *parent = (uint32_t *)malloc((size_t)node_count * sizeof(uint32_t));
    uint32_t *heap = (uint32_t *)malloc((size_t)node_count * sizeof(uint32_t));
    uint32_t *heap_position = (uint32_t *)malloc((size_t)node_count * sizeof(uint32_t));
    uint8_t *state = (uint8_t *)malloc((size_t)node_count);
    uint32_t *path = (uint32_t *)malloc((size_t)node_count * sizeof(uint32_t));
    assert(coordinate_to_node != NULL && edge_offsets != NULL &&
           edge_targets != NULL && tile_costs != NULL && distance != NULL &&
           parent != NULL && heap != NULL && heap_position != NULL &&
           state != NULL && path != NULL);

    for (uint32_t node = 0u; node < node_count; ++node)
        tile_costs[node] = 1u;

    StrongholdPathGraph graph = { 0 };
    uint32_t required_edges = 0u;
    assert(stronghold_map_graph_build(
        tile_costs, node_count,
        coordinate_to_node, coordinate_count,
        edge_offsets, node_count + 1u,
        edge_targets, max_edges,
        &required_edges, &graph) == STRONGHOLD_MAP_GRAPH_BUILD_OK);
    assert(graph.node_count == node_count);
    assert(graph.edge_count == 320000u && required_edges == graph.edge_count);
    assert(stronghold_path_graph_validate(&graph));

    for (uint32_t from = 0u; from < node_count; ++from) {
        StrongholdMapTilePosition source_position;
        assert(stronghold_map_tile_position(from, &source_position));
        for (uint32_t edge = graph.edge_offsets[from];
             edge < graph.edge_offsets[from + 1u]; ++edge) {
            const uint32_t to = graph.edge_targets[edge];
            StrongholdMapTilePosition destination;
            assert(stronghold_map_tile_position(to, &destination));
            const uint32_t dx = source_position.tile_x > destination.tile_x
                ? source_position.tile_x - destination.tile_x
                : destination.tile_x - source_position.tile_x;
            const uint32_t dy = source_position.tile_y > destination.tile_y
                ? source_position.tile_y - destination.tile_y
                : destination.tile_y - source_position.tile_y;
            assert((dx == 1u && dy == 0u) || (dx == 0u && dy == 1u));
            assert(graph_has_edge(&graph, to, from));
        }
    }

    StrongholdPathWorkspace workspace = {
        distance, parent, heap, heap_position, state, node_count
    };
    uint32_t path_count = 0u;
    uint32_t total_cost = UINT32_MAX;
    assert(stronghold_graph_find_path(
        &graph, 0u, node_count - 1u, &workspace,
        path, node_count, &path_count, &total_cost) == STRONGHOLD_PATH_OK);
    assert(path_count == 401u && total_cost == 400u);
    for (uint32_t i = 1u; i < path_count; ++i)
        assert(graph_has_edge(&graph, path[i - 1u], path[i]));

    tile_costs[40399u] = 0u;
    assert(stronghold_graph_find_path(
        &graph, 0u, node_count - 1u, &workspace,
        path, node_count, &path_count, &total_cost) == STRONGHOLD_PATH_OK);
    for (uint32_t i = 0u; i < path_count; ++i)
        assert(path[i] != 40399u);

    StrongholdPathGraph untouched = { 0 };
    uint32_t short_required = 0u;
    assert(stronghold_map_graph_build(
        tile_costs, node_count,
        coordinate_to_node, coordinate_count,
        edge_offsets, node_count + 1u,
        edge_targets, 1u,
        &short_required, &untouched) ==
        STRONGHOLD_MAP_GRAPH_BUILD_WORKSPACE_TOO_SMALL);
    assert(short_required == 320000u && untouched.node_count == 0u);

    free(path);
    free(state);
    free(heap_position);
    free(heap);
    free(parent);
    free(distance);
    free(tile_costs);
    free(edge_targets);
    free(edge_offsets);
    free(coordinate_to_node);
    puts("PASS: 80,400-tile diamond CSR topology, reciprocal edges, bounded Dijkstra route");
    return 0;
}
