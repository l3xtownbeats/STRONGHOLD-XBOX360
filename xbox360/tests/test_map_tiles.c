#include "map_tiles.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void test_row_and_tile_coordinates(void)
{
    StrongholdMapTilePosition p;
    assert(stronghold_map_tile_position(0u, &p));
    assert(p.serialized_row == 0u && p.serialized_column == 0u);
    assert(p.row_length == 2u && p.tile_x == 0u && p.tile_y == 199u);
    assert(p.lattice_x == 1u && p.lattice_y == 0u);

    assert(stronghold_map_tile_position(1u, &p));
    assert(p.serialized_row == 0u && p.serialized_column == 1u);
    assert(p.tile_x == 0u && p.tile_y == 200u);
    assert(p.lattice_x == 0u && p.lattice_y == 1u);

    assert(stronghold_map_tile_position(2u, &p));
    assert(p.serialized_row == 1u && p.serialized_column == 0u);
    assert(p.row_length == 4u && p.tile_x == 1u && p.tile_y == 198u);
    assert(p.lattice_x == 3u && p.lattice_y == 0u);

    assert(stronghold_map_tile_position(40200u, &p));
    assert(p.serialized_row == 200u && p.serialized_column == 0u);
    assert(p.row_length == 400u && p.tile_x == 200u && p.tile_y == 0u);
    assert(p.lattice_x == 400u && p.lattice_y == 1u);

    assert(stronghold_map_tile_position(80399u, &p));
    assert(p.serialized_row == 399u && p.serialized_column == 1u);
    assert(p.row_length == 2u && p.tile_x == 399u && p.tile_y == 200u);
    assert(p.lattice_x == 399u && p.lattice_y == 400u);
    assert(!stronghold_map_tile_position(80400u, &p));

    uint8_t *visited = (uint8_t *)calloc(400u * 400u, 1u);
    uint8_t *lattice_visited = (uint8_t *)calloc(401u * 401u, 1u);
    assert(visited != NULL && lattice_visited != NULL);
    for (uint32_t i = 0u; i < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++i) {
        assert(stronghold_map_tile_position(i, &p));
        assert(p.tile_x < 400u && p.tile_y < 400u);
        const size_t key = (size_t)p.tile_y * 400u + p.tile_x;
        assert(visited[key] == 0u);
        visited[key] = 1u;
        const size_t lattice_key = (size_t)p.lattice_y * 401u + p.lattice_x;
        assert(lattice_key < 401u * 401u);
        assert(lattice_visited[lattice_key] == 0u);
        lattice_visited[lattice_key] = 1u;
    }
    free(lattice_visited);
    free(visited);
}

static void test_typed_layer_read(void)
{
    const size_t bytes = (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 2u;
    uint8_t *raw = (uint8_t *)calloc(bytes, 1u);
    assert(raw != NULL);
    raw[0] = 0x34u;
    raw[1] = 0x12u;
    raw[(size_t)39999u * 2u] = 0xCDu;
    raw[(size_t)39999u * 2u + 1u] = 0xABu;

    StrongholdMapTileLayer layer;
    assert(stronghold_map_tile_layer_init(raw, bytes, 2u, &layer));
    assert(layer.element_count == STRONGHOLD_MAP_SERIALIZED_TILE_COUNT);
    uint32_t value = 0u;
    assert(stronghold_map_tile_layer_get(&layer, 0u, &value));
    assert(value == 0x1234u);
    assert(stronghold_map_tile_layer_get(&layer, 39999u, &value));
    assert(value == 0xABCDu);
    assert(!stronghold_map_tile_layer_get(&layer, 80400u, &value));
    assert(!stronghold_map_tile_layer_init(raw, bytes - 1u, 2u, &layer));
    assert(!stronghold_map_tile_layer_init(raw, bytes, 3u, &layer));
    free(raw);
}

int main(void)
{
    test_row_and_tile_coordinates();
    test_typed_layer_read();
    puts("PASS: 80,400 MAP tiles; unique coordinates in [0,399]^2");
    return 0;
}
