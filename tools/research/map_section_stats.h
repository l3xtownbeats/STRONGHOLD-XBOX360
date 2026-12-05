#ifndef STRONGHOLD_MAP_SECTION_STATS_H
#define STRONGHOLD_MAP_SECTION_STATS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    STRONGHOLD_MAP_STATS_OK = 0,
    STRONGHOLD_MAP_STATS_INVALID_ARGUMENT,
    STRONGHOLD_MAP_STATS_ALLOCATION_FAILED
} StrongholdMapStatsStatus;

typedef struct {
    uint8_t element_width;
    uint32_t element_count;
    uint32_t minimum;
    uint32_t maximum;
    uint32_t zero_count;
    uint32_t greater_than_255;
    uint32_t greater_equal_512;
    uint32_t distinct_count;
    uint64_t sum;
    uint32_t bit_one_counts[32];
    uint32_t histogram[256];
    bool has_u8_histogram;
} StrongholdMapSectionStats;

/*
 * Computes exact little-endian statistics for 1-, 2- or 4-byte MAP section
 * elements. Distinct values are counted by sorting a private bounded copy;
 * no assumptions are made about the meaning of section values.
 */
StrongholdMapStatsStatus stronghold_map_section_stats(
    const uint8_t *data,
    size_t byte_count,
    uint8_t element_width,
    StrongholdMapSectionStats *stats);

#endif
