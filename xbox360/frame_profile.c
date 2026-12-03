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
        .max_frame_us = profile->max_frame_us,
        .freezes_gt_50ms = profile->freezes_gt_50ms
    };

    profile->window_start_us = now_us;
    profile->frame_time_sum_us = 0u;
    profile->frames = 0u;
    profile->freezes_gt_50ms = 0u;
    profile->max_frame_us = 0u;
    return true;
}
