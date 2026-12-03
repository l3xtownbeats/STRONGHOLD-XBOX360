#include "map_render.h"
#include "terrain_mesh.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    uint8_t *tile_bytes = (uint8_t *)calloc(
        STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, sizeof(uint8_t));
    StrongholdMapDrawCommand *commands =
        (StrongholdMapDrawCommand *)calloc(
            STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, sizeof(*commands));
    assert(tile_bytes != NULL && commands != NULL);

    tile_bytes[0] = 7u;
    tile_bytes[STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 1u] = 9u;
    StrongholdMapTileLayer layer;
    assert(stronghold_map_tile_layer_init(
        tile_bytes, STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, 1u, &layer));

    const StrongholdMapViewport full_map = {
        .left = -10000, .top = -10000,
        .right = 10000, .bottom = 10000
    };
    size_t command_count = 0u;
    assert(stronghold_map_build_draw_list(
        &layer, 16u, 8u, 0, 0, &full_map,
        commands, STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, &command_count));
    assert(command_count == STRONGHOLD_MAP_SERIALIZED_TILE_COUNT);
    assert(commands[0].serialized_index == 0u);
    assert(commands[0].tile_id == 7u);
    assert(commands[command_count - 1u].serialized_index ==
           STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 1u);
    assert(commands[command_count - 1u].tile_id == 9u);

    const StrongholdMapViewport empty = {
        .left = 20000, .top = 20000,
        .right = 20100, .bottom = 20100
    };
    assert(stronghold_map_build_draw_list(
        &layer, 16u, 8u, 0, 0, &empty,
        commands, STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, &command_count));
    assert(command_count == 0u);
    assert(!stronghold_map_build_draw_list(
        &layer, 16u, 8u, 0, 0, &full_map,
        commands, 1u, &command_count));

    uint16_t *heights = (uint16_t *)calloc(
        STRONGHOLD_TERRAIN_VERTEX_COUNT, sizeof(uint16_t));
    StrongholdTerrainVertex *vertices =
        (StrongholdTerrainVertex *)calloc(
            STRONGHOLD_TERRAIN_VERTEX_COUNT, sizeof(*vertices));
    uint32_t *indices = (uint32_t *)calloc(
        STRONGHOLD_TERRAIN_INDEX_COUNT, sizeof(*indices));
    assert(heights != NULL && vertices != NULL && indices != NULL);

    heights[0] = 2u;
    heights[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u] = 3u;
    assert(stronghold_terrain_build_vertices(
        heights, STRONGHOLD_TERRAIN_VERTEX_COUNT,
        16u, 8u, 4u, 640, 40,
        vertices, STRONGHOLD_TERRAIN_VERTEX_COUNT));
    assert(vertices[0].z == 8);
    assert(vertices[0].u == 0u && vertices[0].v == 0u);
    assert(vertices[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u].u == 65535u);
    assert(vertices[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u].v == 65535u);
    assert(vertices[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u].z == 12);
    assert(!stronghold_terrain_build_vertices(
        heights, STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u,
        16u, 8u, 4u, 640, 40,
        vertices, STRONGHOLD_TERRAIN_VERTEX_COUNT));

    size_t index_count = 0u;
    assert(stronghold_terrain_build_indices(
        indices, STRONGHOLD_TERRAIN_INDEX_COUNT, &index_count));
    assert(index_count == STRONGHOLD_TERRAIN_INDEX_COUNT);
    assert(indices[0] == 199u * 401u);
    assert(indices[1] == indices[0] + 1u);
    assert(indices[2] == indices[0] + 402u);
    assert(indices[3] == indices[0]);
    /* Serialized cells 0 and 1 share the complete edge, not copied vertices. */
    assert(indices[5] == indices[6]);
    assert(indices[2] == indices[7]);
    for (size_t i = 0u; i < index_count; ++i)
        assert(indices[i] < STRONGHOLD_TERRAIN_VERTEX_COUNT);
    assert(!stronghold_terrain_build_indices(
        indices, STRONGHOLD_TERRAIN_INDEX_COUNT - 1u, &index_count));
    assert(index_count == 0u);

    free(indices);
    free(vertices);
    free(heights);
    free(commands);
    free(tile_bytes);
    puts("PASS");
    return 0;
}
