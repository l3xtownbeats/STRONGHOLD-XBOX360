#include "map_section_stats.h"

#include <stdlib.h>
#include <string.h>

static uint32_t read_le_value(const uint8_t *p, uint8_t width)
{
    if (width == 1u)
        return p[0];
    uint32_t value = (uint32_t)p[0] | ((uint32_t)p[1] << 8);
    if (width >= 3u)
        value |= (uint32_t)p[2] << 16;
    if (width == 4u)
        value |= (uint32_t)p[3] << 24;
    return value;
}

static int compare_u32(const void *left, const void *right)
{
    const uint32_t a = *(const uint32_t *)left;
    const uint32_t b = *(const uint32_t *)right;
    return (a > b) - (a < b);
}

StrongholdMapStatsStatus stronghold_map_section_stats(
    const uint8_t *data,
    size_t byte_count,
    uint8_t element_width,
    StrongholdMapSectionStats *stats)
{
    if (stats == NULL)
        return STRONGHOLD_MAP_STATS_INVALID_ARGUMENT;
    memset(stats, 0, sizeof(*stats));
    if (data == NULL || (element_width != 1u && element_width != 2u &&
        element_width != 4u) || byte_count == 0u ||
        byte_count % element_width != 0u ||
        byte_count / element_width > UINT32_MAX)
        return STRONGHOLD_MAP_STATS_INVALID_ARGUMENT;

    const size_t count = byte_count / element_width;
    if (count > SIZE_MAX / sizeof(uint32_t))
        return STRONGHOLD_MAP_STATS_INVALID_ARGUMENT;
    uint32_t *sorted = (uint32_t *)malloc(count * sizeof(*sorted));
    if (sorted == NULL)
        return STRONGHOLD_MAP_STATS_ALLOCATION_FAILED;

    stats->element_width = element_width;
    stats->element_count = (uint32_t)count;
    stats->minimum = UINT32_MAX;
    stats->has_u8_histogram = element_width == 1u;

    for (size_t i = 0u; i < count; ++i) {
        const uint32_t value = read_le_value(data + i * element_width,
                                             element_width);
        sorted[i] = value;
        if (value < stats->minimum)
            stats->minimum = value;
        if (value > stats->maximum)
            stats->maximum = value;
        if (value == 0u)
            ++stats->zero_count;
        if (value > 255u)
            ++stats->greater_than_255;
        if (value >= 512u)
            ++stats->greater_equal_512;
        stats->sum += value;
        for (uint32_t bit = 0u; bit < (uint32_t)element_width * 8u; ++bit) {
            if ((value & (UINT32_C(1) << bit)) != 0u)
                ++stats->bit_one_counts[bit];
        }
        if (stats->has_u8_histogram)
            ++stats->histogram[value];
    }

    qsort(sorted, count, sizeof(*sorted), compare_u32);
    stats->distinct_count = 1u;
    for (size_t i = 1u; i < count; ++i) {
        if (sorted[i] != sorted[i - 1u])
            ++stats->distinct_count;
    }
    free(sorted);
    return STRONGHOLD_MAP_STATS_OK;
}
