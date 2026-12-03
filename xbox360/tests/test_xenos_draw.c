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

    puts("XENOS_INDEX_BATCH_PASS indices=482400 batches=8 max=65535");
    return 0;
}
