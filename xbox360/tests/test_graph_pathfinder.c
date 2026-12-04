#include "graph_pathfinder.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

enum { NODE_COUNT = 4, EDGE_COUNT = 4 };

typedef struct {
    uint32_t distance[NODE_COUNT];
    uint32_t parent[NODE_COUNT];
    uint32_t heap[NODE_COUNT];
    uint32_t heap_position[NODE_COUNT];
    uint8_t state[NODE_COUNT];
} TestWorkspace;

static StrongholdPathWorkspace make_workspace(TestWorkspace *storage, uint32_t capacity)
{
    const StrongholdPathWorkspace workspace = {
        storage->distance, storage->parent, storage->heap,
        storage->heap_position, storage->state, capacity
    };
    return workspace;
}

static StrongholdPathGraph make_graph(
    const uint32_t *offsets,
    const uint32_t *targets,
    const uint8_t *costs)
{
    const StrongholdPathGraph graph = {
        NODE_COUNT, EDGE_COUNT, offsets, targets, costs
    };
    return graph;
}

static void test_shortest_weighted_route(void)
{
    const uint32_t offsets[NODE_COUNT + 1u] = { 0u, 2u, 3u, 4u, 4u };
    const uint32_t targets[EDGE_COUNT] = { 2u, 1u, 3u, 3u };
    const uint8_t costs[NODE_COUNT] = { 1u, 9u, 1u, 1u };
    const StrongholdPathGraph graph = make_graph(offsets, targets, costs);
    TestWorkspace storage = { 0 };
    StrongholdPathWorkspace workspace = make_workspace(&storage, NODE_COUNT);
    uint32_t path[NODE_COUNT] = { 0u };
    uint32_t count = 0u;
    uint32_t cost = UINT32_MAX;

    assert(stronghold_path_graph_validate(&graph));
    assert(stronghold_graph_find_path(
        &graph, 0u, 3u, &workspace, path, NODE_COUNT, &count, &cost) ==
        STRONGHOLD_PATH_OK);
    assert(count == 3u && cost == 2u);
    assert(path[0] == 0u && path[1] == 2u && path[2] == 3u);
}

static void test_blocked_nodes(void)
{
    const uint32_t offsets[NODE_COUNT + 1u] = { 0u, 2u, 3u, 4u, 4u };
    const uint32_t targets[EDGE_COUNT] = { 2u, 1u, 3u, 3u };
    const uint8_t costs[NODE_COUNT] = { 1u, 2u, 0u, 1u };
    const StrongholdPathGraph graph = make_graph(offsets, targets, costs);
    TestWorkspace storage = { 0 };
    StrongholdPathWorkspace workspace = make_workspace(&storage, NODE_COUNT);
    uint32_t path[NODE_COUNT] = { 0u };
    uint32_t count = 0u;
    uint32_t cost = UINT32_MAX;

    assert(stronghold_graph_find_path(
        &graph, 0u, 3u, &workspace, path, NODE_COUNT, &count, &cost) ==
        STRONGHOLD_PATH_OK);
    assert(count == 3u && cost == 3u);
    assert(path[0] == 0u && path[1] == 1u && path[2] == 3u);
}

static void test_deterministic_tie_break(void)
{
    const uint32_t offsets[NODE_COUNT + 1u] = { 0u, 2u, 3u, 4u, 4u };
    /* Reverse edge order is intentional; tie-break is by node index. */
    const uint32_t targets[EDGE_COUNT] = { 2u, 1u, 3u, 3u };
    const uint8_t costs[NODE_COUNT] = { 1u, 1u, 1u, 1u };
    const StrongholdPathGraph graph = make_graph(offsets, targets, costs);
    TestWorkspace storage = { 0 };
    StrongholdPathWorkspace workspace = make_workspace(&storage, NODE_COUNT);
    uint32_t path[NODE_COUNT] = { 0u };
    uint32_t count = 0u;
    uint32_t cost = UINT32_MAX;

    assert(stronghold_graph_find_path(
        &graph, 0u, 3u, &workspace, path, NODE_COUNT, &count, &cost) ==
        STRONGHOLD_PATH_OK);
    assert(count == 3u && cost == 2u && path[1] == 1u);
}

static void test_no_route_and_same_node(void)
{
    const uint32_t offsets[NODE_COUNT + 1u] = { 0u, 2u, 3u, 4u, 4u };
    const uint32_t targets[EDGE_COUNT] = { 2u, 1u, 3u, 3u };
    const uint8_t costs[NODE_COUNT] = { 1u, 0u, 0u, 1u };
    const StrongholdPathGraph graph = make_graph(offsets, targets, costs);
    TestWorkspace storage = { 0 };
    StrongholdPathWorkspace workspace = make_workspace(&storage, NODE_COUNT);
    uint32_t path[NODE_COUNT] = { 0u };
    uint32_t count = 99u;
    uint32_t cost = 0u;

    assert(stronghold_graph_find_path(
        &graph, 0u, 3u, &workspace, path, NODE_COUNT, &count, &cost) ==
        STRONGHOLD_PATH_NO_ROUTE);
    assert(count == 0u && cost == UINT32_MAX);
    assert(stronghold_graph_find_path(
        &graph, 0u, 0u, &workspace, path, NODE_COUNT, &count, &cost) ==
        STRONGHOLD_PATH_OK);
    assert(count == 1u && cost == 0u && path[0] == 0u);
}

static void test_output_capacity_and_workspace(void)
{
    const uint32_t offsets[NODE_COUNT + 1u] = { 0u, 2u, 3u, 4u, 4u };
    const uint32_t targets[EDGE_COUNT] = { 2u, 1u, 3u, 3u };
    const uint8_t costs[NODE_COUNT] = { 1u, 1u, 1u, 1u };
    const StrongholdPathGraph graph = make_graph(offsets, targets, costs);
    TestWorkspace storage = { 0 };
    StrongholdPathWorkspace workspace = make_workspace(&storage, NODE_COUNT);
    uint32_t small_path[2] = { 0xABCDEF01u, 0xABCDEF02u };
    uint32_t count = 0u;
    uint32_t cost = UINT32_MAX;

    assert(stronghold_graph_find_path(
        &graph, 0u, 3u, &workspace, small_path, 2u, &count, &cost) ==
        STRONGHOLD_PATH_OUTPUT_TOO_SMALL);
    assert(count == 3u && cost == 2u);
    assert(small_path[0] == 0xABCDEF01u && small_path[1] == 0xABCDEF02u);

    workspace.capacity = NODE_COUNT - 1u;
    assert(stronghold_graph_find_path(
        &graph, 0u, 3u, &workspace, small_path, 2u, &count, &cost) ==
        STRONGHOLD_PATH_WORKSPACE_TOO_SMALL);
}

static void test_invalid_csr_and_arguments(void)
{
    const uint32_t offsets[NODE_COUNT + 1u] = { 0u, 2u, 3u, 4u, 4u };
    const uint32_t bad_end[NODE_COUNT + 1u] = { 0u, 2u, 3u, 4u, 3u };
    const uint32_t bad_targets[EDGE_COUNT] = { 2u, 1u, 3u, NODE_COUNT };
    const uint8_t costs[NODE_COUNT] = { 1u, 1u, 1u, 1u };
    const StrongholdPathGraph bad_offsets = make_graph(bad_end, bad_targets, costs);
    const StrongholdPathGraph bad_target = make_graph(offsets, bad_targets, costs);
    TestWorkspace storage = { 0 };
    StrongholdPathWorkspace workspace = make_workspace(&storage, NODE_COUNT);
    uint32_t path[NODE_COUNT] = { 0u };
    uint32_t count = 0u;
    uint32_t cost = 0u;

    assert(!stronghold_path_graph_validate(&bad_offsets));
    assert(stronghold_graph_find_path(
        &bad_offsets, 0u, 3u, &workspace, path, NODE_COUNT, &count, &cost) ==
        STRONGHOLD_PATH_INVALID_GRAPH);
    assert(!stronghold_path_graph_validate(&bad_target));
    assert(stronghold_graph_find_path(
        &bad_target, 0u, 3u, &workspace, path, NODE_COUNT, &count, &cost) ==
        STRONGHOLD_PATH_INVALID_GRAPH);
    assert(stronghold_graph_find_path(
        &bad_target, 0u, 3u, &workspace, path, NODE_COUNT, NULL, &cost) ==
        STRONGHOLD_PATH_INVALID_ARGUMENT);
}

int main(void)
{
    test_shortest_weighted_route();
    test_blocked_nodes();
    test_deterministic_tie_break();
    test_no_route_and_same_node();
    test_output_capacity_and_workspace();
    test_invalid_csr_and_arguments();
    puts("PASS: deterministic CSR graph pathfinder");
    return 0;
}
