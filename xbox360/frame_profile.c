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

const char *stronghold_frame_stage_name(StrongholdFrameStage stage)
{
    static const char *const names[STRONGHOLD_FRAME_STAGE_COUNT] = {
        "input", "guest_upload", "present_wait", "draw_resolve",
        "present_submit", "guest_ack", "frame_pacing"
    };
    return (unsigned)stage < STRONGHOLD_FRAME_STAGE_COUNT
        ? names[stage] : "invalid";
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

void stronghold_frame_profile_stage_record(
    StrongholdFrameProfile *profile,
    StrongholdFrameStage stage,
    uint64_t elapsed_us)
{
    if (profile == NULL || (unsigned)stage >= STRONGHOLD_FRAME_STAGE_COUNT)
        return;
    const size_t index = (size_t)stage;
    if (UINT64_MAX - profile->stage_time_sum_us[index] < elapsed_us)
        profile->stage_time_sum_us[index] = UINT64_MAX;
    else
        profile->stage_time_sum_us[index] += elapsed_us;

    const uint32_t bounded = elapsed_us > UINT32_MAX
        ? UINT32_MAX : (uint32_t)elapsed_us;
    if (bounded > profile->stage_max_us[index])
        profile->stage_max_us[index] = bounded;
    if (profile->stage_samples[index] != UINT32_MAX)
        ++profile->stage_samples[index];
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
    for (size_t i = 0u; i < STRONGHOLD_FRAME_STAGE_COUNT; ++i) {
        const uint32_t samples = profile->stage_samples[i];
        const uint64_t sum = profile->stage_time_sum_us[i];
        report->stages[i] = (StrongholdFrameStageReport){
            .average_us = samples == 0u ? 0u :
                (sum / samples > UINT32_MAX ? UINT32_MAX : (uint32_t)(sum / samples)),
            .max_us = profile->stage_max_us[i],
            .samples = samples
        };
    }

    profile->window_start_us = now_us;
    profile->frame_time_sum_us = 0u;
    profile->frames = 0u;
    profile->freezes_gt_50ms = 0u;
    profile->max_frame_us = 0u;
    for (size_t i = 0u; i < STRONGHOLD_FRAME_STAGE_COUNT; ++i) {
        profile->stage_time_sum_us[i] = 0u;
        profile->stage_max_us[i] = 0u;
        profile->stage_samples[i] = 0u;
    }
    return true;
}
