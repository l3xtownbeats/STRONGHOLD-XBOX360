#ifndef STRONGHOLD_MONOTONIC_CLOCK_H
#define STRONGHOLD_MONOTONIC_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

/* Returns CLOCK_MONOTONIC in microseconds; false on invalid output or clock error. */
bool stronghold_monotonic_time_us(uint64_t *microseconds);

#endif
