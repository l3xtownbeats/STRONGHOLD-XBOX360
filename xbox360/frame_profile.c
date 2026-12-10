#include "frame_profile.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

enum {
    STRONGHOLD_FRAME_REPORT_WINDOW_US = 1000000u,
    STRONGHOLD_FRAME_FREEZE_THRESHOLD_US = 50000u,
    STRONGHOLD_FRAME_HISTOGRAM_BUCKET_US = 1000u
};

uint64_t stronghold_frame_ticks_to_us(uint64_t ticks)
{
    return (ticks / 1995u) * 4u + ((ticks % 1995u) * 4u) / 1995u;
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

void stronghold_frame_profile_add_stage(
    StrongholdFrameProfile *profile,
    StrongholdFrameStage stage,
    uint64_t duration_us)
{
    if (profile == NULL || (unsigned)stage >= STRONGHOLD_FRAME_STAGE_COUNT)
        return;

    const uint32_t sample_us = duration_us > UINT32_MAX
        ? UINT32_MAX : (uint32_t)duration_us;
    if (UINT64_MAX - profile->stage_time_sum_us[stage] < duration_us)
        profile->stage_time_sum_us[stage] = UINT64_MAX;
    else
        profile->stage_time_sum_us[stage] += duration_us;
    if (profile->stage_samples[stage] != UINT32_MAX)
        ++profile->stage_samples[stage];
    if (sample_us > profile->stage_max_us[stage])
        profile->stage_max_us[stage] = sample_us;
}

static uint32_t frame_percentile_us(
    const StrongholdFrameProfile *profile,
    uint32_t percentile)
{
    if (profile->frames == 0u || percentile == 0u || percentile > 100u)
        return 0u;

    const uint64_t target =
        ((uint64_t)profile->frames * percentile + 99u) / 100u;
    uint64_t cumulative = 0u;
    for (uint32_t bucket = 0u;
         bucket < STRONGHOLD_FRAME_HISTOGRAM_BUCKETS;
         ++bucket) {
        cumulative += profile->frame_histogram[bucket];
        if (cumulative >= target) {
            const uint64_t upper_us =
                ((uint64_t)bucket + 1u) * STRONGHOLD_FRAME_HISTOGRAM_BUCKET_US - 1u;
            return upper_us > UINT32_MAX ? UINT32_MAX : (uint32_t)upper_us;
        }
    }
    return profile->max_frame_us;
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
    if (profile->frames != UINT32_MAX)
        ++profile->frames;
    if (UINT64_MAX - profile->frame_time_sum_us < frame_us)
        profile->frame_time_sum_us = UINT64_MAX;
    else
        profile->frame_time_sum_us += frame_us;

    const uint32_t frame_sample_us = frame_us > UINT32_MAX
        ? UINT32_MAX : (uint32_t)frame_us;
    if (frame_sample_us > profile->max_frame_us)
        profile->max_frame_us = frame_sample_us;
    uint64_t bucket = frame_us / STRONGHOLD_FRAME_HISTOGRAM_BUCKET_US;
    if (bucket >= STRONGHOLD_FRAME_HISTOGRAM_BUCKETS)
        bucket = STRONGHOLD_FRAME_HISTOGRAM_BUCKETS - 1u;
    if (profile->frame_histogram[bucket] != UINT16_MAX)
        ++profile->frame_histogram[bucket];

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
        .p95_frame_us = frame_percentile_us(profile, 95u),
        .p99_frame_us = frame_percentile_us(profile, 99u),
        .max_frame_us = profile->max_frame_us,
        .freezes_gt_50ms = profile->freezes_gt_50ms
    };

    for (uint32_t stage = 0u; stage < STRONGHOLD_FRAME_STAGE_COUNT; ++stage) {
        const uint32_t samples = profile->stage_samples[stage];
        const uint64_t total_us = profile->stage_time_sum_us[stage];
        report->stages[stage] = (StrongholdFrameStageReport){
            .total_us = total_us,
            .samples = samples,
            .average_us = samples == 0u ? 0u :
                (total_us / samples > UINT32_MAX
                    ? UINT32_MAX : (uint32_t)(total_us / samples)),
            .max_us = profile->stage_max_us[stage]
        };
    }

    profile->window_start_us = now_us;
    profile->frame_time_sum_us = 0u;
    profile->frames = 0u;
    profile->freezes_gt_50ms = 0u;
    profile->max_frame_us = 0u;
    memset(profile->frame_histogram, 0, sizeof(profile->frame_histogram));
    memset(profile->stage_time_sum_us, 0, sizeof(profile->stage_time_sum_us));
    memset(profile->stage_samples, 0, sizeof(profile->stage_samples));
    memset(profile->stage_max_us, 0, sizeof(profile->stage_max_us));
    return true;
}
