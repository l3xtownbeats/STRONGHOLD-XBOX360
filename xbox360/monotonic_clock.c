#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "monotonic_clock.h"

#include <time.h>

bool stronghold_monotonic_time_us(uint64_t *microseconds)
{
    if (microseconds == NULL)
        return false;

    struct timespec now = { 0 };
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0 ||
        now.tv_sec < (time_t)0 || now.tv_nsec < 0L || now.tv_nsec >= 1000000000L)
        return false;

    const uint64_t seconds = (uint64_t)now.tv_sec;
    const uint64_t fraction_us = (uint64_t)now.tv_nsec / 1000u;
    if (seconds > (UINT64_MAX - fraction_us) / 1000000u)
        return false;

    *microseconds = seconds * 1000000u + fraction_us;
    return true;
}
