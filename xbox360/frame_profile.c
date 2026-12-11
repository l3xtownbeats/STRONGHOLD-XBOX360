#include "frame_profile.h"

#include <limits.h>
#include <stddef.h>

enum {
    STRONGHOLD_FRAME_REPORT_WINDOW_US = 1000000u,
    STRONGHOLD_FRAME_FREEZE_THRESHOLD_US = 50000u
};

uint64_t stronghold_frame_ticks_to_us(uint64_t ticks)
{
    return (ticks / 1995u) * 4u + ((ticks % 1995u) * 4u) / 1995u;
}

/*
 * Nearest-rank percentile reported at the upper edge of a 1 ms bucket.
 * The final bucket is an overflow bucket; max_frame_us retains the exact
 * (saturated) maximum for long-frame diagnosis.
 */
static uint32_t percentile_frame_time_us(
    const StrongholdFrameProfile *profile,
    uint32_t percentile)
{
    if (profile == NULL || profile->frames == 0u ||
        percentile == 0u || percentile > 100u)
        return 0u;

    const uint64_t rank =
        ((uint64_t)profile->frames * percentile + 99u) / 100u;
    uint64_t cumulative = 0u;
    for (uint32_t bucket = 0u;
         bucket < STRONGHOLD_FRAME_PROFILE_HISTOGRAM_BUCKETS;
         ++bucket) {
        cumulative += profile->frame_time_histogram[bucket];
        if (cumulative >= rank) {
            if (bucket == STRONGHOLD_FRAME_PROFILE_OVERFLOW_BUCKET)
                return 1000000u;
            return (bucket + 1u) * 1000u;
        }
    }

    /* Defensive fallback if saturated counters ever disagree with frames. */
    return profile->max_frame_us;
}

void stronghold_frame_profile_init(StrongholdFrameProfile *profile, uint64_t now_us)
{
    if (profile == NULL)
        return;
    *profile = (StrongholdFrameProfile){
        .window_start_us = now_us,
        .last_frame_us = now_us
    };
}

bool stronghold_frame_profile_record(
    StrongholdFrameProfile *profile,
    uint64_t now_us,
    StrongholdFrameReport *report)
{
    if (profile == NULL || report == NULL || now_us < profile->last_frame_us ||
        now_us < profile->window_start_us)
        return false;

    const uint64_t frame_us = now_us - profile->last_frame_us;
    profile->last_frame_us = now_us;

    uint64_t histogram_bucket = frame_us / 1000u;
    if (histogram_bucket > STRONGHOLD_FRAME_PROFILE_OVERFLOW_BUCKET)
        histogram_bucket = STRONGHOLD_FRAME_PROFILE_OVERFLOW_BUCKET;
    if (profile->frame_time_histogram[histogram_bucket] != UINT32_MAX)
        ++profile->frame_time_histogram[histogram_bucket];
    if (profile->frames != UINT32_MAX)
        ++profile->frames;
    if (UINT64_MAX - profile->frame_time_sum_us < frame_us)
        profile->frame_time_sum_us = UINT64_MAX;
    else
        profile->frame_time_sum_us += frame_us;
    if (frame_us > profile->max_frame_us)
        profile->max_frame_us = frame_us > UINT32_MAX ? UINT32_MAX : (uint32_t)frame_us;
    if (frame_us > STRONGHOLD_FRAME_FREEZE_THRESHOLD_US &&
        profile->freezes_gt_50ms != UINT32_MAX)
        ++profile->freezes_gt_50ms;

    const uint64_t elapsed_us = now_us - profile->window_start_us;
    if (elapsed_us < STRONGHOLD_FRAME_REPORT_WINDOW_US || profile->frames == 0u)
        return false;

    *report = (StrongholdFrameReport){
        .elapsed_us = elapsed_us,
        .fps_milli = ((uint64_t)profile->frames * 1000000000u) / elapsed_us,
        .frames = profile->frames,
        .average_frame_us = profile->frame_time_sum_us / profile->frames > UINT32_MAX
            ? UINT32_MAX : (uint32_t)(profile->frame_time_sum_us / profile->frames),
        .median_frame_us = percentile_frame_time_us(profile, 50u),
        .p95_frame_us = percentile_frame_time_us(profile, 95u),
        .p99_frame_us = percentile_frame_time_us(profile, 99u),
        .max_frame_us = profile->max_frame_us,
        .freezes_gt_50ms = profile->freezes_gt_50ms
    };

    profile->window_start_us = now_us;
    profile->frame_time_sum_us = 0u;
    profile->frames = 0u;
    profile->freezes_gt_50ms = 0u;
    profile->max_frame_us = 0u;
    for (uint32_t bucket = 0u;
         bucket < STRONGHOLD_FRAME_PROFILE_HISTOGRAM_BUCKETS;
         ++bucket)
        profile->frame_time_histogram[bucket] = 0u;
    return true;
}
