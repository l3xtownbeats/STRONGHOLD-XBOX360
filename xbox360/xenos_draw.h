#ifndef STRONGHOLD_XENOS_DRAW_H
#define STRONGHOLD_XENOS_DRAW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_XENOS_MAX_DRAW_INDICES = 65535u
};

/* Runtime submission; index_address is an xsdk_gpu_address() result. */
bool stronghold_xenos_draw_indexed(
    uint32_t index_address,
    uint32_t total_indices,
    bool indices_32_bit);

/*
 * Return one triangle-list packet from a 32-bit-index mesh. The batch limit
 * is rounded down to a whole primitive; callers advance first_index by the
 * returned count. This is host-testable without the XSDK runtime.
 */
static inline bool stronghold_xenos_index_batch(
    uint32_t total_indices,
    uint32_t first_index,
    uint32_t *batch_count)
{
    if (batch_count == 0 || total_indices == 0u ||
        (total_indices % 3u) != 0u || first_index >= total_indices ||
        (first_index % 3u) != 0u)
        return false;

    const uint32_t remaining = total_indices - first_index;
    uint32_t count = remaining;
    if (count > STRONGHOLD_XENOS_MAX_DRAW_INDICES)
        count = STRONGHOLD_XENOS_MAX_DRAW_INDICES;
    count -= count % 3u;
    if (count == 0u)
        return false;

    *batch_count = count;
    return true;
}

/*
 * Xenos indexed-draw memory is big-endian. Pack against the actual vertex
 * domain: the terrain grid uses 160801 vertices, while the per-tile map
 * quad mesh uses 321600. Validate every index before touching destination.
 */
static inline bool stronghold_xenos_pack_indices_be_bounded(
    const uint32_t *source,
    uint32_t index_count,
    uint32_t vertex_count,
    uint8_t *destination,
    size_t destination_capacity)
{
    if (source == 0 || destination == 0 || index_count == 0u ||
        vertex_count == 0u ||
        destination_capacity / 4u < (size_t)index_count)
        return false;

    for (uint32_t i = 0u; i < index_count; ++i) {
        if (source[i] >= vertex_count)
            return false;
    }

    for (uint32_t i = 0u; i < index_count; ++i) {
        const uint32_t value = source[i];
        destination[(size_t)i * 4u + 0u] = (uint8_t)(value >> 24);
        destination[(size_t)i * 4u + 1u] = (uint8_t)(value >> 16);
        destination[(size_t)i * 4u + 2u] = (uint8_t)(value >> 8);
        destination[(size_t)i * 4u + 3u] = (uint8_t)value;
    }
    return true;
}

/* Terrain-grid compatibility wrapper: valid indices are 0..160800. */
static inline bool stronghold_xenos_pack_indices_be(
    const uint32_t *source,
    uint32_t index_count,
    uint8_t *destination,
    size_t destination_capacity)
{
    return stronghold_xenos_pack_indices_be_bounded(
        source, index_count, 160801u, destination, destination_capacity);
}

#endif
