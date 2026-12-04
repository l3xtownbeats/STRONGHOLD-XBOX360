#include "graph_pathfinder.h"

#include <stddef.h>

enum {
    PATH_NODE_UNSEEN = 0u,
    PATH_NODE_OPEN = 1u,
    PATH_NODE_CLOSED = 2u
};

#define PATH_NONE UINT32_MAX
#define PATH_INFINITY UINT32_MAX

static bool path_heap_less(
    const StrongholdPathWorkspace *workspace,
    uint32_t left_index,
    uint32_t right_index)
{
    const uint32_t left_node = workspace->heap[left_index];
    const uint32_t right_node = workspace->heap[right_index];
    const uint32_t left_distance = workspace->distance[left_node];
    const uint32_t right_distance = workspace->distance[right_node];
    if (left_distance != right_distance)
        return left_distance < right_distance;
    return left_node < right_node;
}

static void path_heap_swap(
    StrongholdPathWorkspace *workspace,
    uint32_t left_index,
    uint32_t right_index)
{
    const uint32_t left_node = workspace->heap[left_index];
    const uint32_t right_node = workspace->heap[right_index];
    workspace->heap[left_index] = right_node;
    workspace->heap[right_index] = left_node;
    workspace->heap_position[left_node] = right_index;
    workspace->heap_position[right_node] = left_index;
}

static void path_heap_sift_up(
    StrongholdPathWorkspace *workspace,
    uint32_t index)
{
    while (index > 0u) {
        const uint32_t parent = (index - 1u) / 2u;
        if (!path_heap_less(workspace, index, parent))
            break;
        path_heap_swap(workspace, index, parent);
        index = parent;
    }
}

static void path_heap_sift_down(
    StrongholdPathWorkspace *workspace,
    uint32_t heap_count,
    uint32_t index)
{
    while (index < heap_count / 2u) {
        const uint32_t left = index * 2u + 1u;
        const uint32_t right = left + 1u;
        uint32_t smallest = left;
        if (right < heap_count && path_heap_less(workspace, right, left))
            smallest = right;
        if (!path_heap_less(workspace, smallest, index))
            break;
        path_heap_swap(workspace, index, smallest);
        index = smallest;
    }
}

static bool path_heap_push(
    StrongholdPathWorkspace *workspace,
    uint32_t *heap_count,
    uint32_t node)
{
    if (*heap_count >= workspace->capacity)
        return false;
    const uint32_t index = *heap_count;
    workspace->heap[index] = node;
    workspace->heap_position[node] = index;
    *heap_count += 1u;
    path_heap_sift_up(workspace, index);
    return true;
}

static uint32_t path_heap_pop(
    StrongholdPathWorkspace *workspace,
    uint32_t *heap_count)
{
    const uint32_t result = workspace->heap[0];
    const uint32_t last_index = *heap_count - 1u;
    const uint32_t last_node = workspace->heap[last_index];
    *heap_count = last_index;
    workspace->heap_position[result] = PATH_NONE;
    if (*heap_count > 0u) {
        workspace->heap[0] = last_node;
        workspace->heap_position[last_node] = 0u;
        path_heap_sift_down(workspace, *heap_count, 0u);
    }
    return result;
}

bool stronghold_path_graph_validate(const StrongholdPathGraph *graph)
{
    if (graph == NULL || graph->node_count == 0u ||
        graph->edge_offsets == NULL || graph->node_costs == NULL ||
        (graph->edge_count > 0u && graph->edge_targets == NULL))
        return false;
    if (graph->edge_offsets[0] != 0u ||
        graph->edge_offsets[graph->node_count] != graph->edge_count)
        return false;

    for (uint32_t node = 0u; node < graph->node_count; ++node) {
        const uint32_t begin = graph->edge_offsets[node];
        const uint32_t end = graph->edge_offsets[node + 1u];
        if (begin > end || end > graph->edge_count)
            return false;
        for (uint32_t edge = begin; edge < end; ++edge) {
            if (graph->edge_targets[edge] >= graph->node_count)
                return false;
        }
    }
    return true;
}

static bool path_workspace_valid(
    const StrongholdPathGraph *graph,
    const StrongholdPathWorkspace *workspace)
{
    return graph != NULL && workspace != NULL &&
        workspace->distance != NULL &&
        workspace->parent != NULL &&
        workspace->heap != NULL &&
        workspace->heap_position != NULL &&
        workspace->state != NULL;
}

StrongholdPathStatus stronghold_graph_find_path(
    const StrongholdPathGraph *graph,
    uint32_t start,
    uint32_t goal,
    StrongholdPathWorkspace *workspace,
    uint32_t *path,
    uint32_t path_capacity,
    uint32_t *path_count,
    uint32_t *total_cost)
{
    if (path_count != NULL)
        *path_count = 0u;
    if (total_cost != NULL)
        *total_cost = PATH_INFINITY;
    if (path_count == NULL || total_cost == NULL ||
        !path_workspace_valid(graph, workspace) ||
        (path == NULL && path_capacity != 0u) ||
        start >= graph->node_count || goal >= graph->node_count)
        return STRONGHOLD_PATH_INVALID_ARGUMENT;
    if (workspace->capacity < graph->node_count)
        return STRONGHOLD_PATH_WORKSPACE_TOO_SMALL;
    if (!stronghold_path_graph_validate(graph))
        return STRONGHOLD_PATH_INVALID_GRAPH;
    if (graph->node_costs[start] == 0u || graph->node_costs[goal] == 0u)
        return STRONGHOLD_PATH_NO_ROUTE;

    for (uint32_t node = 0u; node < graph->node_count; ++node) {
        workspace->distance[node] = PATH_INFINITY;
        workspace->parent[node] = PATH_NONE;
        workspace->heap_position[node] = PATH_NONE;
        workspace->state[node] = PATH_NODE_UNSEEN;
    }

    workspace->distance[start] = 0u;
    workspace->parent[start] = start;
    uint32_t heap_count = 0u;
    if (!path_heap_push(workspace, &heap_count, start))
        return STRONGHOLD_PATH_WORKSPACE_TOO_SMALL;
    workspace->state[start] = PATH_NODE_OPEN;

    while (heap_count > 0u) {
        const uint32_t current = path_heap_pop(workspace, &heap_count);
        workspace->state[current] = PATH_NODE_CLOSED;
        if (current == goal)
            break;

        const uint32_t first_edge = graph->edge_offsets[current];
        const uint32_t past_edge = graph->edge_offsets[current + 1u];
        for (uint32_t edge = first_edge; edge < past_edge; ++edge) {
            const uint32_t next = graph->edge_targets[edge];
            const uint8_t enter_cost = graph->node_costs[next];
            if (enter_cost == 0u ||
                workspace->state[next] == PATH_NODE_CLOSED)
                continue;
            if (workspace->distance[current] >= PATH_INFINITY - enter_cost)
                continue;

            const uint32_t candidate =
                workspace->distance[current] + (uint32_t)enter_cost;
            if (candidate < workspace->distance[next]) {
                workspace->distance[next] = candidate;
                workspace->parent[next] = current;
                if (workspace->state[next] == PATH_NODE_UNSEEN) {
                    if (!path_heap_push(workspace, &heap_count, next))
                        return STRONGHOLD_PATH_WORKSPACE_TOO_SMALL;
                    workspace->state[next] = PATH_NODE_OPEN;
                } else {
                    path_heap_sift_up(
                        workspace, workspace->heap_position[next]);
                }
            } else if (candidate == workspace->distance[next] &&
                       current < workspace->parent[next]) {
                /* Stable tie-break independent of CSR edge ordering. */
                workspace->parent[next] = current;
            }
        }
    }

    if (workspace->state[goal] != PATH_NODE_CLOSED)
        return STRONGHOLD_PATH_NO_ROUTE;

    uint32_t required = 0u;
    uint32_t cursor = goal;
    for (;;) {
        if (cursor >= graph->node_count || required >= graph->node_count)
            return STRONGHOLD_PATH_INVALID_GRAPH;
        required += 1u;
        if (cursor == start)
            break;
        cursor = workspace->parent[cursor];
        if (cursor == PATH_NONE)
            return STRONGHOLD_PATH_INVALID_GRAPH;
    }

    *path_count = required;
    *total_cost = workspace->distance[goal];
    if (path == NULL || path_capacity < required)
        return STRONGHOLD_PATH_OUTPUT_TOO_SMALL;

    cursor = goal;
    for (uint32_t index = 0u; index < required; ++index) {
        path[index] = cursor;
        if (cursor == start)
            break;
        cursor = workspace->parent[cursor];
    }
    for (uint32_t left = 0u; left < required / 2u; ++left) {
        const uint32_t right = required - 1u - left;
        const uint32_t temporary = path[left];
        path[left] = path[right];
        path[right] = temporary;
    }
    return STRONGHOLD_PATH_OK;
}
