#include "monotonic_clock.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    uint64_t first = 0u;
    uint64_t second = 0u;

    assert(!stronghold_monotonic_time_us(NULL));
    assert(stronghold_monotonic_time_us(&first));
    assert(stronghold_monotonic_time_us(&second));
    assert(second >= first);
    assert(second > 0u);

    puts("PASS: CLOCK_MONOTONIC returns valid nondecreasing microseconds");
    return 0;
}
