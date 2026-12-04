#ifndef STRONGHOLD_GRAPH_PATHFINDER_H
#define STRONGHOLD_GRAPH_PATHFINDER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    STRONGHOLD_PATH_OK = 0,
    STRONGHOLD_PATH_INVALID_ARGUMENT,
    STRONGHOLD_PATH_INVALID_GRAPH,
    STRONGHOLD_PATH_WORKSPACE_TOO_SMALL,
    STRONGHOLD_PATH_NO_ROUTE,
    STRONGHOLD_PATH_OUTPUT_TOO_SMALL
} StrongholdPathStatus;

/*
 * Directed CSR movement graph.
 *
 * edge_offsets contains node_count + 1 entries. Outgoing edges for node n are
 * edge_targets[edge_offsets[n] .. edge_offsets[n + 1]).
 * node_costs[n] is the cost to enter node n; zero marks a blocked node.
 *
 * This API deliberately does not assign meanings to Stronghold MAP sections.
 * A MAP adapter must supply proven adjacency and passability before use.
 */
typedef struct {
    uint32_t node_count;
    uint32_t edge_count;
    const uint32_t *edge_offsets;
    const uint32_t *edge_targets;
    const uint8_t *node_costs;
} StrongholdPathGraph;

/* Caller-owned scratch; each array has at least node_count entries. */
typedef struct {
    uint32_t *distance;
    uint32_t *parent;
    uint32_t *heap;
    uint32_t *heap_position;
    uint8_t *state;
    uint32_t capacity;
} StrongholdPathWorkspace;

/* Validates CSR bounds and every edge destination. */
bool stronghold_path_graph_validate(const StrongholdPathGraph *graph);

/*
 * Deterministic Dijkstra search. The returned path includes start and goal.
 * Entering a node adds node_costs[node]; the start node costs zero.
 *
 * OUTPUT_TOO_SMALL reports the required path_count and total_cost without
 * modifying path[]. NO_ROUTE returns path_count=0 and total_cost=UINT32_MAX.
 * No heap allocation, I/O, floating point or mutable global state is used.
 */
StrongholdPathStatus stronghold_graph_find_path(
    const StrongholdPathGraph *graph,
    uint32_t start,
    uint32_t goal,
    StrongholdPathWorkspace *workspace,
    uint32_t *path,
    uint32_t path_capacity,
    uint32_t *path_count,
    uint32_t *total_cost);

#endif
