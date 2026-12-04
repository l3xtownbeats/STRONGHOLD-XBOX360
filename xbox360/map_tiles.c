#include "map_tiles.h"

#include <string.h>

static uint32_t first_half_row(uint32_t index)
{
    uint32_t low = 0u;
    uint32_t high = 199u;
    while (low < high) {
        const uint32_t middle = low + (high - low) / 2u;
        const uint32_t end_exclusive = (middle + 1u) * (middle + 2u);
        if (index < end_exclusive)
            high = middle;
        else
            low = middle + 1u;
    }
    return low;
}

bool stronghold_map_tile_layer_init(
    const uint8_t *data, size_t byte_count, uint8_t element_width,
    StrongholdMapTileLayer *layer)
{
    if (layer == NULL)
        return false;
    memset(layer, 0, sizeof(*layer));
    if (data == NULL ||
        (element_width != 1u && element_width != 2u && element_width != 4u))
        return false;

    const size_t expected =
        (size_t)STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * element_width;
    if (byte_count != expected)
        return false;

    layer->data = data;
    layer->byte_count = byte_count;
    layer->element_count = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT;
    layer->element_width = element_width;
    return true;
}

bool stronghold_map_tile_layer_get(
    const StrongholdMapTileLayer *layer, uint32_t serialized_index,
    uint32_t *value)
{
    if (value != NULL)
        *value = 0u;
    if (layer == NULL || value == NULL || layer->data == NULL ||
        layer->element_count != STRONGHOLD_MAP_SERIALIZED_TILE_COUNT ||
        serialized_index >= layer->element_count ||
        (layer->element_width != 1u &&
         layer->element_width != 2u &&
         layer->element_width != 4u))
        return false;

    const size_t offset = (size_t)serialized_index * layer->element_width;
    if (offset > layer->byte_count ||
        layer->element_width > layer->byte_count - offset)
        return false;

    uint32_t decoded = 0u;
    for (uint8_t i = 0u; i < layer->element_width; ++i)
        decoded |= (uint32_t)layer->data[offset + i] << (8u * i);
    *value = decoded;
    return true;
}

bool stronghold_map_tile_layer_histogram_u8(
    const StrongholdMapTileLayer *layer,
    StrongholdMapByteHistogram *histogram)
{
    if (histogram == NULL)
        return false;
    memset(histogram, 0, sizeof(*histogram));

    if (layer == NULL || layer->data == NULL ||
        layer->element_count != STRONGHOLD_MAP_SERIALIZED_TILE_COUNT ||
        layer->element_width != 1u ||
        layer->byte_count != STRONGHOLD_MAP_SERIALIZED_TILE_COUNT)
        return false;

    histogram->minimum = UINT32_MAX;
    for (uint32_t i = 0u; i < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++i) {
        const uint8_t value = layer->data[i];
        ++histogram->counts[value];
        if (value < histogram->minimum)
            histogram->minimum = value;
        if (value > histogram->maximum)
            histogram->maximum = value;
        if (value == 0u)
            ++histogram->zero_count;
    }

    for (uint32_t value = 0u; value < 256u; ++value) {
        if (histogram->counts[value] != 0u)
            ++histogram->unique_count;
    }
    return true;
}

bool stronghold_map_tile_position(
    uint32_t serialized_index, StrongholdMapTilePosition *position)
{
    if (position == NULL)
        return false;
    memset(position, 0, sizeof(*position));
    if (serialized_index >= STRONGHOLD_MAP_SERIALIZED_TILE_COUNT)
        return false;

    uint32_t row;
    uint32_t column;
    uint32_t row_length;
    if (serialized_index < 40200u) {
        row = first_half_row(serialized_index);
        const uint32_t row_start = row * (row + 1u);
        column = serialized_index - row_start;
        row_length = 2u * (row + 1u);
    } else {
        const uint32_t reversed_index =
            (STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 1u) - serialized_index;
        const uint32_t reversed_row = first_half_row(reversed_index);
        const uint32_t row_start = reversed_row * (reversed_row + 1u);
        const uint32_t reversed_column = reversed_index - row_start;
        row_length = 2u * (reversed_row + 1u);
        row = 399u - reversed_row;
        column = row_length - 1u - reversed_column;
    }

    const uint32_t center_offset =
        row < 200u ? 199u - row : row - 200u;
    const uint32_t tile_x = row;
    const uint32_t tile_y = column + center_offset;
    const uint32_t lattice_x = row < 200u
        ? 2u * row + 1u - column
        : 400u - column;
    const uint32_t lattice_y = row < 200u
        ? column
        : 2u * (row - 200u) + 1u + column;
    if (column >= row_length ||
        tile_x >= STRONGHOLD_MAP_TILE_SIDE ||
        tile_y >= STRONGHOLD_MAP_TILE_SIDE ||
        lattice_x > 400u || lattice_y > 400u)
        return false;

    position->serialized_row = (uint16_t)row;
    position->serialized_column = (uint16_t)column;
    position->row_length = (uint16_t)row_length;
    position->tile_x = (uint16_t)tile_x;
    position->tile_y = (uint16_t)tile_y;
    position->lattice_x = (uint16_t)lattice_x;
    position->lattice_y = (uint16_t)lattice_y;
    return true;
}

bool stronghold_map_tile_index_from_xy(
    uint16_t tile_x, uint16_t tile_y, uint32_t *serialized_index)
{
    if (serialized_index != NULL)
        *serialized_index = 0u;
    if (serialized_index == NULL ||
        tile_x >= STRONGHOLD_MAP_TILE_SIDE ||
        tile_y >= STRONGHOLD_MAP_TILE_SIDE)
        return false;

    uint32_t index = 0u;
    if (tile_x < 200u) {
        const uint32_t row = tile_x;
        const uint32_t minimum_y = 199u - row;
        const uint32_t column = (uint32_t)tile_y >= minimum_y
            ? (uint32_t)tile_y - minimum_y : UINT32_MAX;
        const uint32_t row_length = 2u * (row + 1u);
        if (column >= row_length)
            return false;
        index = row * (row + 1u) + column;
        if (index >= 40200u)
            return false;
    } else {
        const uint32_t row = tile_x;
        const uint32_t reversed_row = 399u - row;
        const uint32_t minimum_y = row - 200u;
        const uint32_t column = (uint32_t)tile_y >= minimum_y
            ? (uint32_t)tile_y - minimum_y : UINT32_MAX;
        const uint32_t row_length = 2u * (reversed_row + 1u);
        if (column >= row_length)
            return false;
        const uint32_t reversed_column = row_length - 1u - column;
        const uint32_t reversed_index =
            reversed_row * (reversed_row + 1u) + reversed_column;
        if (reversed_index >= 40200u)
            return false;
        index = (STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 1u) -
                reversed_index;
    }

    StrongholdMapTilePosition verify;
    if (!stronghold_map_tile_position(index, &verify) ||
        verify.tile_x != tile_x || verify.tile_y != tile_y)
        return false;
    *serialized_index = index;
    return true;
}

bool stronghold_map_tile_index_from_xy_for_size(
    uint16_t tile_x, uint16_t tile_y, uint16_t map_size,
    uint32_t *serialized_index)
{
    if (serialized_index != NULL)
        *serialized_index = 0u;
    if (serialized_index == NULL ||
        (map_size != 160u && map_size != 200u &&
         map_size != 300u && map_size != 400u))
        return false;

    /*
     * Section 1050 stores the map side. The published Sourcehold coordinate
     * model documents that smaller maps occupy the centre of the shared
     * 400x400 game-coordinate domain. Intersect that centred half-open square
     * with the serialized 80,400-cell diamond; never assume map_size^2
     * serialized cells (a 300 map intersects the diamond in 70,200 cells).
     */
    const uint32_t origin =
        (STRONGHOLD_MAP_TILE_SIDE - (uint32_t)map_size) / 2u;
    const uint32_t limit = origin + map_size;
    if (tile_x < origin || tile_y < origin ||
        tile_x >= limit || tile_y >= limit)
        return false;

    return stronghold_map_tile_index_from_xy(
        tile_x, tile_y, serialized_index);
}
