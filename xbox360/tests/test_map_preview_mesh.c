#include "map_preview_mesh.h"

#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

int main(void)
{
    StrongholdMapPreviewMeshResult result = {0};
    StrongholdMapMeshVertex *vertices = calloc(
        STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT, sizeof(*vertices));
    uint32_t *indices = calloc(
        STRONGHOLD_MAP_PREVIEW_INDEX_COUNT, sizeof(*indices));
    assert(vertices != NULL && indices != NULL);

    assert(!stronghold_map_preview_mesh_build(
        199u, 200u, 1280u, 720u, vertices,
        STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT, indices,
        STRONGHOLD_MAP_PREVIEW_INDEX_COUNT, &result));
    assert(result.tile_count == 0u && result.vertex_count == 0u);
    assert(!stronghold_map_preview_mesh_build(
        200u, 200u, 1280u, 720u, vertices,
        STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT - 1u, indices,
        STRONGHOLD_MAP_PREVIEW_INDEX_COUNT, &result));
    assert(!stronghold_map_preview_mesh_build(
        200u, 200u, 1280u, 720u, vertices,
        STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT, indices,
        STRONGHOLD_MAP_PREVIEW_INDEX_COUNT - 1u, &result));
    assert(stronghold_map_preview_mesh_build(
        200u, 200u, 1280u, 720u, vertices,
        STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT, indices,
        STRONGHOLD_MAP_PREVIEW_INDEX_COUNT, &result));

    assert(result.tile_count == 40000u);
    assert(result.vertex_count == 160000u);
    assert(result.index_count == 240000u);
    assert(result.half_tile_width > 0.0f);
    assert(fabsf(result.half_tile_height * 2.0f - result.half_tile_width) < 0.0001f);
    assert(indices[0] == 0u && indices[1] == 1u && indices[5] == 3u);
    assert(indices[120000] == 80000u);
    assert(indices[239994] == 159996u && indices[239999] == 159999u);
    assert(fabsf(vertices[0].u - 0.0025f) < 0.000001f);
    assert(fabsf(vertices[0].v - 0.0025f) < 0.000001f);
    assert(vertices[0].u == vertices[1].u && vertices[1].u == vertices[2].u);
    assert(vertices[0].v == vertices[1].v && vertices[1].v == vertices[2].v);
    assert(vertices[0].y < vertices[1].y);
    assert(vertices[2].y > vertices[0].y);
    assert(vertices[3].x < vertices[0].x && vertices[1].x > vertices[0].x);

    result = (StrongholdMapPreviewMeshResult){0};
    assert(!stronghold_map_preview_mesh_build(
        200u, 200u, 63u, 720u, vertices,
        STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT, indices,
        STRONGHOLD_MAP_PREVIEW_INDEX_COUNT, &result));
    assert(result.tile_count == 0u);

    free(indices);
    free(vertices);
    return 0;
}
