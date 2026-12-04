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
    uint32_t outside = UINT32_MAX;
    assert(!stronghold_map_tile_index_from_xy(0u, 0u, &outside));
    assert(outside == 0u);
    assert(!stronghold_map_tile_index_from_xy(399u, 399u, &outside));
    assert(stronghold_map_tile_index_from_xy(200u, 0u, &outside));
    assert(outside == 40200u);
    free(lattice_visited);
    free(visited);
}

static void test_runtime_map_size_bounds(void)
{
    static const uint16_t sizes[] = {160u, 200u, 300u, 400u};
    static const uint16_t origins[] = {120u, 100u, 50u, 0u};

    for (size_t i = 0u; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
        const uint16_t size = sizes[i];
        const uint16_t origin = origins[i];
        uint32_t index = UINT32_MAX;

        /* The world centre remains available in all supported map sizes. */
        assert(stronghold_map_tile_index_from_xy_for_size(
            200u, 200u, size, &index));
        assert(index < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT);

        /* The active map is a centred square, not the entire 400x400 domain. */
        if (origin != 0u) {
            assert(!stronghold_map_tile_index_from_xy_for_size(
                (uint16_t)(origin - 1u), 200u, size, &index));
        }
        assert(!stronghold_map_tile_index_from_xy_for_size(
            (uint16_t)(origin + size), 200u, size, &index));
        assert(!stronghold_map_tile_index_from_xy_for_size(
            200u, (uint16_t)(origin + size), size, &index));
    }

    uint32_t index = UINT32_MAX;
    assert(!stronghold_map_tile_index_from_xy_for_size(
        200u, 200u, 250u, &index));
    assert(index == 0u);
}

static void test_centered_map_size_serialized_cell_counts(void)
{
    static const uint16_t sizes[] = {160u, 200u, 300u, 400u};
    static const uint16_t origins[] = {120u, 100u, 50u, 0u};
    static const uint32_t expected_cells[] = {25600u, 40000u, 70200u, 80400u};

    for (size_t i = 0u; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
        const uint32_t origin = origins[i];
        const uint32_t limit = origin + sizes[i];
        uint32_t count = 0u;
        for (uint32_t serialized = 0u;
             serialized < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT;
             ++serialized) {
            StrongholdMapTilePosition position;
            assert(stronghold_map_tile_position(serialized, &position));
            const bool inside =
                position.tile_x >= origin && position.tile_x < limit &&
                position.tile_y >= origin && position.tile_y < limit;
            uint32_t inverse = UINT32_MAX;
            const bool accepted = stronghold_map_tile_index_from_xy_for_size(
                position.tile_x, position.tile_y, sizes[i], &inverse);
            assert(accepted == inside);
            if (inside) {
                assert(inverse == serialized);
                ++count;
            }
        }
        assert(count == expected_cells[i]);
    }
}

static void test_byte_layer_histogram(void)
{
    uint8_t *raw = (uint8_t *)calloc(
        STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, sizeof(*raw));
    assert(raw != NULL);
    raw[0] = 8u;
    raw[1] = 255u;
    raw[STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 1u] = 8u;

    StrongholdMapTileLayer layer;
    assert(stronghold_map_tile_layer_init(
        raw, STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, 1u, &layer));

    StrongholdMapByteHistogram histogram;
    assert(stronghold_map_tile_layer_histogram_u8(&layer, &histogram));
    assert(histogram.minimum == 0u);
    assert(histogram.maximum == 255u);
    assert(histogram.unique_count == 3u);
    assert(histogram.zero_count == STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 3u);
    assert(histogram.counts[0u] == STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 3u);
    assert(histogram.counts[8u] == 2u);
    assert(histogram.counts[255u] == 1u);

    assert(!stronghold_map_tile_layer_histogram_u8(NULL, &histogram));
    assert(histogram.unique_count == 0u && histogram.zero_count == 0u);
    free(raw);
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
        uint32_t inverse = UINT32_MAX;
        assert(stronghold_map_tile_index_from_xy(
            actual.tile_x, actual.tile_y, &inverse));
        assert(inverse == index);
    }
}

int main(void)
{
    test_exhaustive_sourcehold_coordinate_oracle();
    test_row_and_tile_coordinates();
    test_runtime_map_size_bounds();
    test_centered_map_size_serialized_cell_counts();
    test_byte_layer_histogram();
    test_typed_layer_read();
    puts("PASS: 80,400 MAP tiles; unique coordinates in [0,399]^2");
    return 0;
}
