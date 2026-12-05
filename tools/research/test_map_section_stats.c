#include "map_section_stats.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_u8_histogram_and_counts(void)
{
    const uint8_t bytes[] = {0u, 1u, 1u, 255u, 7u, 0u};
    StrongholdMapSectionStats stats;
    assert(stronghold_map_section_stats(bytes, sizeof(bytes), 1u, &stats) ==
        STRONGHOLD_MAP_STATS_OK);
    assert(stats.element_count == 6u && stats.minimum == 0u &&
        stats.maximum == 255u && stats.zero_count == 2u);
    assert(stats.distinct_count == 4u && stats.sum == 264u);
    assert(stats.histogram[0] == 2u && stats.histogram[1] == 2u &&
        stats.histogram[7] == 1u && stats.histogram[255] == 1u);
    assert(stats.bit_one_counts[0] == 2u);
    assert(stats.bit_one_counts[7] == 1u);
}

static void test_u16_little_endian_and_exact_distinct(void)
{
    const uint8_t bytes[] = {0x00u,0x00u, 0x00u,0x02u,
        0x00u,0x02u, 0xFFu,0xFFu};
    StrongholdMapSectionStats stats;
    assert(stronghold_map_section_stats(bytes, sizeof(bytes), 2u, &stats) ==
        STRONGHOLD_MAP_STATS_OK);
    assert(stats.element_count == 4u && stats.minimum == 0u &&
        stats.maximum == 65535u && stats.zero_count == 1u);
    assert(stats.distinct_count == 3u && stats.sum == 131071u);
    assert(stats.greater_than_255 == 3u && stats.greater_equal_512 == 3u);
    assert(stats.bit_one_counts[0] == 1u && stats.bit_one_counts[15] == 1u);
}

static void test_u32_values_do_not_index_a_65536_entry_table(void)
{
    const uint8_t bytes[] = {
        0x00u,0x00u,0x00u,0x00u,
        0x00u,0x02u,0x00u,0x00u,
        0x00u,0x00u,0x00u,0x80u,
        0xFFu,0xFFu,0xFFu,0xFFu,
        0x00u,0x02u,0x00u,0x00u
    };
    StrongholdMapSectionStats stats;
    assert(stronghold_map_section_stats(bytes, sizeof(bytes), 4u, &stats) ==
        STRONGHOLD_MAP_STATS_OK);
    assert(stats.element_count == 5u && stats.minimum == 0u &&
        stats.maximum == UINT32_MAX && stats.zero_count == 1u);
    assert(stats.distinct_count == 4u);
    assert(stats.sum == UINT64_C(0x100002200));
    assert(stats.greater_than_255 == 4u && stats.greater_equal_512 == 4u);
    assert(stats.bit_one_counts[9] == 2u);
    assert(stats.bit_one_counts[31] == 2u);
}

static void test_rejects_bad_width_and_partial_element(void)
{
    const uint8_t bytes[] = {1u,2u,3u};
    StrongholdMapSectionStats stats;
    assert(stronghold_map_section_stats(bytes, sizeof(bytes), 3u, &stats) ==
        STRONGHOLD_MAP_STATS_INVALID_ARGUMENT);
    assert(stronghold_map_section_stats(bytes, sizeof(bytes), 2u, &stats) ==
        STRONGHOLD_MAP_STATS_INVALID_ARGUMENT);
    assert(stronghold_map_section_stats(NULL, sizeof(bytes), 1u, &stats) ==
        STRONGHOLD_MAP_STATS_INVALID_ARGUMENT);
    assert(stronghold_map_section_stats(bytes, sizeof(bytes), 1u, NULL) ==
        STRONGHOLD_MAP_STATS_INVALID_ARGUMENT);
}

int main(void)
{
    test_u8_histogram_and_counts();
    test_u16_little_endian_and_exact_distinct();
    test_u32_values_do_not_index_a_65536_entry_table();
    test_rejects_bad_width_and_partial_element();
    puts("PASS: exact MAP section stats for little-endian u8/u16/u32 values");
    return 0;
}
