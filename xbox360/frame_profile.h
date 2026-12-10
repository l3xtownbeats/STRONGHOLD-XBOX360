#ifndef STRONGHOLD_FRAME_PROFILE_H
#define STRONGHOLD_FRAME_PROFILE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    STRONGHOLD_FRAME_PROFILE_STAGE_SAMPLES = 64u
};

typedef enum {
    STRONGHOLD_FRAME_STAGE_INPUT = 0,
    STRONGHOLD_FRAME_STAGE_PREPARE,
    STRONGHOLD_FRAME_STAGE_PRESENT_BEGIN,
    STRONGHOLD_FRAME_STAGE_DRAW,
    STRONGHOLD_FRAME_STAGE_PRESENT_END,
    STRONGHOLD_FRAME_STAGE_GPU_WAIT,
    STRONGHOLD_FRAME_STAGE_COUNT
} StrongholdFrameStage;

typedef struct {
    uint64_t total_us;
    uint32_t total_samples;
    uint32_t max_us;
    uint32_t stored_samples;
    uint32_t next_sample;
    uint32_t samples_us[STRONGHOLD_FRAME_PROFILE_STAGE_SAMPLES];
} StrongholdFrameStageProfile;

typedef struct {
    uint32_t samples;
    uint32_t average_us;
    uint32_t median_us;
    uint32_t p95_us;
    uint32_t p99_us;
    uint32_t max_us;
} StrongholdFrameStageReport;

typedef struct {
    uint64_t window_start_us;
    uint64_t last_frame_us;
    uint64_t frame_time_sum_us;
    uint32_t frames;
    uint32_t freezes_gt_50ms;
    uint32_t max_frame_us;
    StrongholdFrameStageProfile frame_times;
    StrongholdFrameStageProfile stages[STRONGHOLD_FRAME_STAGE_COUNT];
} StrongholdFrameProfile;

typedef struct {
    uint64_t elapsed_us;
    uint64_t fps_milli;
    uint32_t frames;
    uint32_t average_frame_us;
    uint32_t median_frame_us;
    uint32_t p95_frame_us;
    uint32_t p99_frame_us;
    uint32_t max_frame_us;
    uint32_t freezes_gt_50ms;
    StrongholdFrameStageReport stages[STRONGHOLD_FRAME_STAGE_COUNT];
} StrongholdFrameReport;

/* XSDK stores a GPU clock sample as high/low/high. Both high-word writes
 * must land before consuming it; the low word may validly be UINT32_MAX. */
bool stronghold_gpu_clock_high_words_complete(
    uint32_t high_before,
    uint32_t high_after);

uint64_t stronghold_frame_ticks_to_us(uint64_t ticks);

const char *stronghold_frame_stage_name(StrongholdFrameStage stage);

void stronghold_frame_profile_init(StrongholdFrameProfile *profile, uint64_t now_us);

void stronghold_frame_profile_stage_record(
    StrongholdFrameProfile *profile,
    StrongholdFrameStage stage,
    uint64_t duration_us);

/* Returns true once a complete >=1-second window is available. */
bool stronghold_frame_profile_record(
    StrongholdFrameProfile *profile,
    uint64_t now_us,
    StrongholdFrameReport *report);

#endif
