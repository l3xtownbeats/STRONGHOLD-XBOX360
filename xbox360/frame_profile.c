#include "frame_profile.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

enum {
    STRONGHOLD_FRAME_REPORT_WINDOW_US = 1000000u,
    STRONGHOLD_FRAME_FREEZE_THRESHOLD_US = 50000u
};

static const char *const stage_names[STRONGHOLD_FRAME_STAGE_COUNT] = {
    "input",
    "prepare",
    "present_begin",
    "cpu_draw",
    "present_end",
    "gpu_wait"
};

bool stronghold_frame_clock_sample_complete(
    volatile const uint32_t *clock_words,
    uint32_t unwritten_word)
{
    /* XSDK writes high/low/high. Both high words must be present. The low
     * word is not a completion marker: UINT32_MAX is valid immediately before
     * the 32-bit counter wraps. */
    return clock_words != NULL &&
        clock_words[0] != unwritten_word &&
        clock_words[2] != unwritten_word;
}

uint64_t stronghold_frame_ticks_to_us(uint64_t ticks)
{
    return (ticks / 1995u) * 4u + ((ticks % 1995u) * 4u) / 1995u;
}

const char *stronghold_frame_stage_name(StrongholdFrameStage stage)
{
    if ((uint32_t)stage >= STRONGHOLD_FRAME_STAGE_COUNT)
        return "invalid";
    return stage_names[stage];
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

static void sample_record(StrongholdFrameStageProfile *sample, uint64_t duration_us)
{
    if (sample == NULL)
        return;
    const uint32_t duration = duration_us > UINT32_MAX
        ? UINT32_MAX : (uint32_t)duration_us;
    if (sample->total_samples != UINT32_MAX)
        ++sample->total_samples;
    if (UINT64_MAX - sample->total_us < duration_us)
        sample->total_us = UINT64_MAX;
    else
        sample->total_us += duration_us;
    if (duration > sample->max_us)
        sample->max_us = duration;
    sample->samples_us[sample->next_sample] = duration;
    sample->next_sample =
        (sample->next_sample + 1u) % STRONGHOLD_FRAME_PROFILE_STAGE_SAMPLES;
    if (sample->stored_samples < STRONGHOLD_FRAME_PROFILE_STAGE_SAMPLES)
        ++sample->stored_samples;
}

void stronghold_frame_profile_stage_record(
    StrongholdFrameProfile *profile,
    StrongholdFrameStage stage,
    uint64_t duration_us)
{
    if (profile == NULL || (uint32_t)stage >= STRONGHOLD_FRAME_STAGE_COUNT)
        return;
    sample_record(&profile->stages[stage], duration_us);
}

static void sort_samples(
    uint32_t *values,
    uint32_t count)
{
    for (uint32_t i = 1u; i < count; ++i) {
        const uint32_t value = values[i];
        uint32_t j = i;
        while (j != 0u && values[j - 1u] > value) {
            values[j] = values[j - 1u];
            --j;
        }
        values[j] = value;
    }
}

static uint32_t percentile_nearest_rank(
    const uint32_t *sorted,
    uint32_t count,
    uint32_t percentile)
{
    if (sorted == NULL || count == 0u)
        return 0u;
    uint32_t rank = (count * percentile + 99u) / 100u;
    if (rank == 0u)
        rank = 1u;
    if (rank > count)
        rank = count;
    return sorted[rank - 1u];
}

static StrongholdFrameStageReport stage_report(
    const StrongholdFrameStageProfile *stage)
{
    StrongholdFrameStageReport report = {0};
    if (stage == NULL || stage->stored_samples == 0u ||
        stage->total_samples == 0u)
        return report;

    uint32_t sorted[STRONGHOLD_FRAME_PROFILE_STAGE_SAMPLES];
    const uint32_t count = stage->stored_samples;
    memcpy(sorted, stage->samples_us, (size_t)count * sizeof(sorted[0]));
    sort_samples(sorted, count);

    report.samples = stage->total_samples;
    report.average_us = stage->total_us / stage->total_samples > UINT32_MAX
        ? UINT32_MAX : (uint32_t)(stage->total_us / stage->total_samples);
    report.median_us = percentile_nearest_rank(sorted, count, 50u);
    report.p95_us = percentile_nearest_rank(sorted, count, 95u);
    report.p99_us = percentile_nearest_rank(sorted, count, 99u);
    report.max_us = stage->max_us;
    return report;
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
    sample_record(&profile->frame_times, frame_us);

    const uint64_t elapsed_us = now_us - profile->window_start_us;
    if (elapsed_us < STRONGHOLD_FRAME_REPORT_WINDOW_US || profile->frames == 0u)
        return false;

    const StrongholdFrameStageReport frame_time_report = stage_report(&profile->frame_times);
    *report = (StrongholdFrameReport){
        .elapsed_us = elapsed_us,
        .fps_milli = ((uint64_t)profile->frames * 1000000000u) / elapsed_us,
        .frames = profile->frames,
        .average_frame_us = profile->frame_time_sum_us / profile->frames > UINT32_MAX
            ? UINT32_MAX : (uint32_t)(profile->frame_time_sum_us / profile->frames),
        .median_frame_us = frame_time_report.median_us,
        .p95_frame_us = frame_time_report.p95_us,
        .p99_frame_us = frame_time_report.p99_us,
        .max_frame_us = profile->max_frame_us,
        .freezes_gt_50ms = profile->freezes_gt_50ms
    };
    for (uint32_t stage = 0u; stage < STRONGHOLD_FRAME_STAGE_COUNT; ++stage)
        report->stages[stage] = stage_report(&profile->stages[stage]);

    profile->window_start_us = now_us;
    profile->frame_time_sum_us = 0u;
    profile->frames = 0u;
    profile->freezes_gt_50ms = 0u;
    profile->max_frame_us = 0u;
    memset(&profile->frame_times, 0, sizeof(profile->frame_times));
    memset(profile->stages, 0, sizeof(profile->stages));
    return true;
}
