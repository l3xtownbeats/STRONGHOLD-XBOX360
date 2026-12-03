#include "map_render.h"
#include "terrain_mesh.h"
#include "terrain_xenos.h"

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
    assert(commands[0].center_x == -3184 && commands[0].center_y == 1592);
    assert(commands[40200u].center_x == 3200 && commands[40200u].center_y == 1600);
    assert(commands[command_count - 1u].center_x == 3184 &&
           commands[command_count - 1u].center_y == 4792);

    const StrongholdMapViewport empty = {
        .left = 20000, .top = 20000,
        .right = 20100, .bottom = 20100
    };
    assert(stronghold_map_build_draw_list(
        &layer, 16u, 8u, 0, 0, &empty,
        commands, STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, &command_count));
    assert(command_count == 0u);
    commands[0].center_x = 0x12345678;
    commands[0].center_y = 0x23456789;
    commands[0].serialized_index = 0x34567890u;
    commands[0].tile_id = 0x45678901u;
    const StrongholdMapDrawCommand untouched = commands[0];
    assert(!stronghold_map_build_draw_list(
        &layer, 16u, 8u, 0, 0, &full_map,
        commands, 1u, &command_count));
    assert(command_count == 0u);
    assert(commands[0].center_x == untouched.center_x);
    assert(commands[0].center_y == untouched.center_y);
    assert(commands[0].serialized_index == untouched.serialized_index);
    assert(commands[0].tile_id == untouched.tile_id);

    uint8_t *cell_seen = (uint8_t *)calloc(400u * 400u, sizeof(uint8_t));
    assert(cell_seen != NULL);
    size_t active_cells = 0u;
    for (uint32_t tile = 0u;
         tile < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++tile) {
        StrongholdMapTilePosition position;
        assert(stronghold_map_tile_position(tile, &position));
        assert(position.tile_x < 400u && position.tile_y < 400u);
        const size_t cell = (size_t)position.tile_y * 400u + position.tile_x;
        assert(cell < 400u * 400u);
        assert(cell_seen[cell] == 0u);
        cell_seen[cell] = 1u;
        ++active_cells;
    }
    assert(active_cells == 80400u);
    free(cell_seen);

    uint16_t *heights = (uint16_t *)calloc(
        STRONGHOLD_TERRAIN_VERTEX_COUNT, sizeof(uint16_t));
    StrongholdTerrainVertex *vertices =
        (StrongholdTerrainVertex *)calloc(
            STRONGHOLD_TERRAIN_VERTEX_COUNT, sizeof(*vertices));
    uint32_t *indices = (uint32_t *)calloc(
        STRONGHOLD_TERRAIN_INDEX_COUNT, sizeof(*indices));
    assert(heights != NULL && vertices != NULL && indices != NULL);

    for (size_t i = 0u; i < STRONGHOLD_TERRAIN_VERTEX_COUNT; ++i)
        heights[i] = (uint16_t)((i * 7u + (i / 401u) * 3u) % 31u);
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

    StrongholdXenosTerrainVertex *gpu_vertices =
        (StrongholdXenosTerrainVertex *)calloc(
            STRONGHOLD_TERRAIN_VERTEX_COUNT, sizeof(*gpu_vertices));
    assert(gpu_vertices != NULL);
    assert(stronghold_terrain_pack_xenos_vertices(
        vertices, STRONGHOLD_TERRAIN_VERTEX_COUNT,
        gpu_vertices, STRONGHOLD_TERRAIN_VERTEX_COUNT));
    assert(gpu_vertices[0].x == (float)vertices[0].x);
    assert(gpu_vertices[0].y == (float)vertices[0].y);
    assert(gpu_vertices[0].z == (float)vertices[0].z);
    assert(gpu_vertices[0].u == 0.0f && gpu_vertices[0].v == 0.0f);
    assert(gpu_vertices[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u].u == 1.0f);
    assert(gpu_vertices[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u].v == 1.0f);
    assert(!stronghold_terrain_pack_xenos_vertices(
        vertices, STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u,
        gpu_vertices, STRONGHOLD_TERRAIN_VERTEX_COUNT));
    assert(!stronghold_terrain_pack_xenos_vertices(
        vertices, STRONGHOLD_TERRAIN_VERTEX_COUNT,
        gpu_vertices, STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u));
    for (uint32_t vertex_y = 0u; vertex_y <= 400u; ++vertex_y) {
        for (uint32_t vertex_x = 0u; vertex_x <= 400u; ++vertex_x) {
            const size_t index = (size_t)vertex_y * 401u + vertex_x;
            assert(vertices[index].z == (int32_t)heights[index] * 4);
            if (vertex_x < 400u) {
                assert(vertices[index + 1u].x - vertices[index].x == 16);
                assert(vertices[index + 1u].y - vertices[index].y == 8);
            }
            if (vertex_y < 400u) {
                assert(vertices[index + 401u].x - vertices[index].x == -16);
                assert(vertices[index + 401u].y - vertices[index].y == 8);
            }
        }
    }
    assert(!stronghold_terrain_build_vertices(
        heights, STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u,
        16u, 8u, 4u, 640, 40,
        vertices, STRONGHOLD_TERRAIN_VERTEX_COUNT));

    /* Invalid late height must fail without modifying any output vertex. */
    const StrongholdTerrainVertex first_before = vertices[0];
    const StrongholdTerrainVertex last_before =
        vertices[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u];
    heights[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u] = UINT16_MAX;
    assert(!stronghold_terrain_build_vertices(
        heights, STRONGHOLD_TERRAIN_VERTEX_COUNT,
        16u, 8u, UINT16_MAX, 640, 40,
        vertices, STRONGHOLD_TERRAIN_VERTEX_COUNT));
    assert(vertices[0].x == first_before.x &&
           vertices[0].y == first_before.y &&
           vertices[0].z == first_before.z &&
           vertices[0].u == first_before.u &&
           vertices[0].v == first_before.v);
    assert(vertices[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u].x == last_before.x &&
           vertices[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u].y == last_before.y &&
           vertices[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u].z == last_before.z &&
           vertices[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u].u == last_before.u &&
           vertices[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u].v == last_before.v);
    heights[STRONGHOLD_TERRAIN_VERTEX_COUNT - 1u] = 3u;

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
    free(gpu_vertices);
    free(vertices);
    free(heights);
    free(commands);
    free(tile_bytes);
    puts("PASS");
    return 0;
}
