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


/* Independent integer oracle mirroring the published Sourcehold
 * SerializedTileIndex/SerializedTilePoint and GameTileIndex equations.
 * This intentionally uses a linear row walk, not production binary search. */
static void reference_serialized_position(uint32_t index,
                                          uint32_t *row_out,
                                          uint32_t *column_out)
{
    uint32_t row = 0u;
    uint32_t column = 0u;
    if (index < 40200u) {
        uint32_t base = 0u;
        while (row < 200u) {
            const uint32_t length = 2u * (row + 1u);
            if (index < base + length) {
                column = index - base;
                break;
            }
            base += length;
            ++row;
        }
    } else {
        const uint32_t reverse = 80399u - index;
        uint32_t reverse_row = 0u;
        uint32_t base = 0u;
        while (reverse_row < 200u) {
            const uint32_t length = 2u * (reverse_row + 1u);
            if (reverse < base + length) {
                const uint32_t reverse_column = reverse - base;
                row = 399u - reverse_row;
                column = length - 1u - reverse_column;
                break;
            }
            base += length;
            ++reverse_row;
        }
    }
    *row_out = row;
    *column_out = column;
}

static void test_exhaustive_sourcehold_coordinate_oracle(void)
{
    for (uint32_t index = 0u; index < 80400u; ++index) {
        uint32_t row = 0u;
        uint32_t column = 0u;
        reference_serialized_position(index, &row, &column);

        const uint32_t center_offset =
            row < 200u ? 199u - row : row - 200u;
        const uint32_t expected_tile_x = row;
        const uint32_t expected_tile_y = column + center_offset;
        const uint32_t expected_lattice_x =
            row < 200u ? 2u * row + 1u - column : 400u - column;
        const uint32_t expected_lattice_y =
            row < 200u ? column : 2u * (row - 200u) + 1u + column;

        /* Sourcehold GameTileIndex::to_serialized_tile_point inverse:
         * game index = row*400 + (199-row)+column in upper half,
         * row*400 + (row-200)+column in lower half. */
        const uint32_t reference_game_index = row * 400u +
            (row < 200u ? 199u - row : row - 200u) + column;
        assert(reference_game_index ==
               expected_tile_x * 400u + expected_tile_y);

        StrongholdMapTilePosition actual;
        assert(stronghold_map_tile_position(index, &actual));
        assert(actual.serialized_row == row);
        assert(actual.serialized_column == column);
        assert(actual.tile_x == expected_tile_x);
        assert(actual.tile_y == expected_tile_y);
        assert(actual.lattice_x == expected_lattice_x);
        assert(actual.lattice_y == expected_lattice_y);
    }
}

static void test_bidirectional_coordinate_mapping(void)
{
    /* Every serialized entry must round-trip through its 2D tile address. */
    for (uint32_t index = 0u;
         index < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++index) {
        StrongholdMapTilePosition position;
        uint32_t recovered = UINT32_MAX;
        assert(stronghold_map_tile_position(index, &position));
        assert(stronghold_map_tile_index_from_position(
            position.tile_x, position.tile_y, &recovered));
        assert(recovered == index);
    }

    /* Enumerate all 160,000 coordinates: precisely 80,400 are in the
     * Sourcehold serialized tile domain; the rest are rejected holes. */
    uint32_t valid_coordinates = 0u;
    for (uint16_t tile_x = 0u; tile_x < STRONGHOLD_MAP_TILE_SIDE; ++tile_x) {
        for (uint16_t tile_y = 0u; tile_y < STRONGHOLD_MAP_TILE_SIDE; ++tile_y) {
            uint32_t index = UINT32_MAX;
            const bool valid = stronghold_map_tile_index_from_position(
                tile_x, tile_y, &index);
            if (!valid) {
                assert(index == 0u);
                continue;
            }

            StrongholdMapTilePosition position;
            assert(index < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT);
            assert(stronghold_map_tile_position(index, &position));
            assert(position.tile_x == tile_x);
            assert(position.tile_y == tile_y);
            ++valid_coordinates;
        }
    }
    assert(valid_coordinates == STRONGHOLD_MAP_SERIALIZED_TILE_COUNT);

    uint32_t index = 0xFFFFFFFFu;
    assert(!stronghold_map_tile_index_from_position(0u, 0u, &index));
    assert(index == 0u);
    assert(!stronghold_map_tile_index_from_position(0u, 198u, &index));
    assert(!stronghold_map_tile_index_from_position(0u, 201u, &index));
    assert(!stronghold_map_tile_index_from_position(399u, 198u, &index));
    assert(!stronghold_map_tile_index_from_position(399u, 201u, &index));
    assert(!stronghold_map_tile_index_from_position(400u, 0u, &index));
    assert(!stronghold_map_tile_index_from_position(0u, 400u, &index));
    assert(!stronghold_map_tile_index_from_position(0u, 199u, NULL));
}
int main(void)
{
    test_exhaustive_sourcehold_coordinate_oracle();
    test_bidirectional_coordinate_mapping();
    test_row_and_tile_coordinates();
    test_typed_layer_read();
    puts("PASS: 80,400 MAP tiles; bidirectional coordinates and strict hole rejection");
    return 0;
}
