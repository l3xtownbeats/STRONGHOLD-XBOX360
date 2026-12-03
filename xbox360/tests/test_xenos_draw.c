#include "xenos_draw.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    uint32_t first = 0u;
    uint32_t batches = 0u;
    uint32_t largest = 0u;

    while (first < 482400u) {
        uint32_t count = 0u;
        assert(stronghold_xenos_index_batch(482400u, first, &count));
        assert(count <= STRONGHOLD_XENOS_MAX_DRAW_INDICES);
        assert((count % 3u) == 0u);
        if (count > largest)
            largest = count;
        first += count;
        ++batches;
    }

    assert(first == 482400u);
    assert(batches == 8u);
    assert(largest == 65535u);

    uint32_t count = 0u;
    assert(!stronghold_xenos_index_batch(0u, 0u, &count));
    assert(!stronghold_xenos_index_batch(10u, 0u, &count));
    assert(!stronghold_xenos_index_batch(12u, 1u, &count));
    assert(!stronghold_xenos_index_batch(12u, 12u, &count));


    const uint32_t sample_indices[] = { 0u, 1u, 65535u, 160800u };
    uint8_t packed[sizeof(sample_indices)];
    assert(stronghold_xenos_pack_indices_be(
        sample_indices, 4u, packed, sizeof(packed)));
    assert(packed[0] == 0u && packed[1] == 0u &&
           packed[2] == 0u && packed[3] == 0u);
    assert(packed[4] == 0u && packed[5] == 0u &&
           packed[6] == 0u && packed[7] == 1u);
    assert(packed[8] == 0u && packed[9] == 0u &&
           packed[10] == 0xFFu && packed[11] == 0xFFu);
    assert(packed[12] == 0u && packed[13] == 2u &&
           packed[14] == 0x74u && packed[15] == 0x20u);
    assert(!stronghold_xenos_pack_indices_be(
        sample_indices, 4u, packed, sizeof(packed) - 1u));
    const uint32_t invalid_index[] = { 1u, 160801u };
    for (size_t i = 0u; i < sizeof(packed); ++i)
        packed[i] = 0xA5u;
    assert(!stronghold_xenos_pack_indices_be(
        invalid_index, 2u, packed, sizeof(packed)));
    for (size_t i = 0u; i < sizeof(packed); ++i)
        assert(packed[i] == 0xA5u);


    /* Per-tile quads have 321600 vertices, beyond the terrain grid's domain. */
    const uint32_t map_quad_indices[] = { 321596u, 321597u, 321598u, 321599u };
    uint8_t map_packed[sizeof(map_quad_indices)];
    assert(stronghold_xenos_pack_indices_be_bounded(
        map_quad_indices, 4u, 321600u, map_packed, sizeof(map_packed)));
    assert(map_packed[12] == 0u && map_packed[13] == 4u &&
           map_packed[14] == 0xE2u && map_packed[15] == 0xFFu);
    for (size_t i = 0u; i < sizeof(map_packed); ++i)
        map_packed[i] = 0x5Au;
    assert(!stronghold_xenos_pack_indices_be_bounded(
        map_quad_indices, 4u, 321599u, map_packed, sizeof(map_packed)));
    for (size_t i = 0u; i < sizeof(map_packed); ++i)
        assert(map_packed[i] == 0x5Au);

    puts("XENOS_INDEX_BATCH_AND_BE_PACK_PASS indices=482400 batches=8 max=65535");

    return 0;
}
