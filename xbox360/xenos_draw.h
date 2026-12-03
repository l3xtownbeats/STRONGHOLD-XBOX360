#ifndef STRONGHOLD_XENOS_DRAW_H
#define STRONGHOLD_XENOS_DRAW_H

#include <stdbool.h>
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

#endif
