#include "map_mesh.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    uint8_t *tile_bytes = (uint8_t *)calloc(
        STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, sizeof(uint8_t));
    StrongholdMapMeshVertex *vertices = (StrongholdMapMeshVertex *)calloc(
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 4u,
        sizeof(*vertices));
    uint32_t *indices = (uint32_t *)calloc(
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 6u,
        sizeof(*indices));
    assert(tile_bytes != NULL && vertices != NULL && indices != NULL);

    for (uint32_t i = 0u; i < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++i)
        tile_bytes[i] = (uint8_t)(i & 1u);

    const StrongholdMapTileUv tile_uvs[2] = {
        { 0.0f, 0.0f, 0.25f, 0.5f },
        { 0.25f, 0.0f, 0.5f, 0.5f }
    };
    StrongholdMapTileLayer layer = {0};
    assert(stronghold_map_tile_layer_init(
        tile_bytes, STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, 1u, &layer));

    const StrongholdMapViewport full_map = {
        .left = -10000, .top = -10000,
        .right = 10000, .bottom = 10000
    };
    StrongholdMapMeshResult result = {0};
    assert(stronghold_map_mesh_build(
        &layer, 16u, 8u, 0, 0, &full_map,
        tile_uvs, 2u, vertices,
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 4u,
        indices, (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 6u,
        &result));
    assert(result.visible_tiles == STRONGHOLD_MAP_SERIALIZED_TILE_COUNT);
    assert(result.vertex_count == 321600u);
    assert(result.index_count == 482400u);

    /* Tile zero projects to (-3184, 1592) and is emitted as a diamond. */
    assert(vertices[0].x == -3184.0f && vertices[0].y == 1584.0f);
    assert(vertices[0].u == 0.0f && vertices[0].v == 0.0f);
    assert(vertices[1].x == -3168.0f && vertices[1].y == 1592.0f);
    assert(vertices[1].u == 0.25f && vertices[1].v == 0.0f);
    assert(vertices[2].x == -3184.0f && vertices[2].y == 1600.0f);
    assert(vertices[2].u == 0.25f && vertices[2].v == 0.5f);
    assert(vertices[3].x == -3200.0f && vertices[3].y == 1592.0f);
    assert(vertices[3].u == 0.0f && vertices[3].v == 0.5f);
    assert(indices[0] == 0u && indices[1] == 1u && indices[2] == 2u);
    assert(indices[3] == 0u && indices[4] == 2u && indices[5] == 3u);
    assert(indices[result.index_count - 1u] == result.vertex_count - 1u);

    const StrongholdMapViewport empty = {
        .left = 20000, .top = 20000,
        .right = 20100, .bottom = 20100
    };
    assert(stronghold_map_mesh_build(
        &layer, 16u, 8u, 0, 0, &empty,
        tile_uvs, 2u, vertices,
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 4u,
        indices, (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 6u,
        &result));
    assert(result.visible_tiles == 0u);
    assert(result.vertex_count == 0u && result.index_count == 0u);

    /* An undersized destination fails before writing either array. */
    vertices[0].x = 123.0f;
    indices[0] = 456u;
    assert(!stronghold_map_mesh_build(
        &layer, 16u, 8u, 0, 0, &full_map,
        tile_uvs, 2u, vertices, 1u, indices,
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 6u, &result));
    assert(result.visible_tiles == 0u);
    assert(vertices[0].x == 123.0f && indices[0] == 456u);

    /* Reject unknown tile IDs and malformed atlas rectangles transactionally. */
    tile_bytes[STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 1u] = 2u;
    assert(!stronghold_map_mesh_build(
        &layer, 16u, 8u, 0, 0, &full_map,
        tile_uvs, 2u, vertices,
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 4u,
        indices, (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 6u,
        &result));
    assert(result.visible_tiles == 0u);
    tile_bytes[STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 1u] = 1u;

    const StrongholdMapTileUv invalid_uvs[2] = {
        { 0.0f, 0.0f, 0.25f, 0.5f },
        { 0.75f, 0.0f, 0.5f, 0.5f }
    };
    assert(!stronghold_map_mesh_build(
        &layer, 16u, 8u, 0, 0, &full_map,
        invalid_uvs, 2u, vertices,
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 4u,
        indices, (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 6u,
        &result));
    assert(result.visible_tiles == 0u);

    /* An undersized index destination also fails before either output is touched. */
    vertices[0].x = 321.0f;
    indices[0] = 654u;
    assert(!stronghold_map_mesh_build(
        &layer, 16u, 8u, 0, 0, &full_map,
        tile_uvs, 2u, vertices,
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 4u,
        indices, 1u, &result));
    assert(result.visible_tiles == 0u);
    assert(result.vertex_count == 0u && result.index_count == 0u);
    assert(vertices[0].x == 321.0f && indices[0] == 654u);

    /* A null result pointer is rejected without dereferencing any other output. */
    assert(!stronghold_map_mesh_build(
        &layer, 16u, 8u, 0, 0, &full_map,
        tile_uvs, 2u, vertices,
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 4u,
        indices, (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 6u,
        NULL));

    /* Degenerate UVs and inverted viewports are rejected transactionally. */
    const StrongholdMapTileUv degenerate_uvs[2] = {
        { 0.0f, 0.0f, 0.25f, 0.5f },
        { 0.25f, 0.0f, 0.25f, 0.5f }
    };
    assert(!stronghold_map_mesh_build(
        &layer, 16u, 8u, 0, 0, &full_map,
        degenerate_uvs, 2u, vertices,
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 4u,
        indices, (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 6u,
        &result));
    const StrongholdMapViewport inverted = {
        .left = 10, .top = 10, .right = 0, .bottom = 0
    };
    assert(!stronghold_map_mesh_build(
        &layer, 16u, 8u, 0, 0, &inverted,
        tile_uvs, 2u, vertices,
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 4u,
        indices, (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 6u,
        &result));
    assert(result.visible_tiles == 0u);

    free(indices);
    free(vertices);
    free(tile_bytes);
    puts("MAP_MESH_PASS tiles=80400 vertices=321600 indices=482400");
    return 0;
}
