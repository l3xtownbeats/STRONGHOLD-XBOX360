#ifndef STRONGHOLD_FRAME_PROFILE_H
#define STRONGHOLD_FRAME_PROFILE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    STRONGHOLD_FRAME_HISTOGRAM_BUCKETS = 2048
};

typedef enum {
    STRONGHOLD_FRAME_STAGE_INPUT_UPDATE = 0,
    STRONGHOLD_FRAME_STAGE_GUEST_FRAME_POLL,
    STRONGHOLD_FRAME_STAGE_PRESENT_ACQUIRE,
    STRONGHOLD_FRAME_STAGE_DRAW_SUBMIT,
    STRONGHOLD_FRAME_STAGE_GPU_FRAME_ACK,
    STRONGHOLD_FRAME_STAGE_COUNT
} StrongholdFrameStage;

typedef struct {
    uint64_t total_us;
    uint32_t samples;
    uint32_t average_us;
    uint32_t max_us;
} StrongholdFrameStageReport;

typedef struct {
    uint64_t window_start_us;
    uint64_t last_frame_us;
    uint64_t frame_time_sum_us;
    uint32_t frames;
    uint32_t freezes_gt_50ms;
    uint32_t max_frame_us;
    uint16_t frame_histogram[STRONGHOLD_FRAME_HISTOGRAM_BUCKETS];
    uint64_t stage_time_sum_us[STRONGHOLD_FRAME_STAGE_COUNT];
    uint32_t stage_samples[STRONGHOLD_FRAME_STAGE_COUNT];
    uint32_t stage_max_us[STRONGHOLD_FRAME_STAGE_COUNT];
} StrongholdFrameProfile;

typedef struct {
    uint64_t elapsed_us;
    uint64_t fps_milli;
    uint32_t frames;
    uint32_t average_frame_us;
    uint32_t p95_frame_us;
    uint32_t p99_frame_us;
    uint32_t max_frame_us;
    uint32_t freezes_gt_50ms;
    StrongholdFrameStageReport stages[STRONGHOLD_FRAME_STAGE_COUNT];
} StrongholdFrameReport;

uint64_t stronghold_frame_ticks_to_us(uint64_t ticks);

void stronghold_frame_profile_init(StrongholdFrameProfile *profile, uint64_t now_us);

void stronghold_frame_profile_add_stage(
    StrongholdFrameProfile *profile,
    StrongholdFrameStage stage,
    uint64_t duration_us);

/* Returns true once a complete >=1-second window is available. */
bool stronghold_frame_profile_record(
    StrongholdFrameProfile *profile,
    uint64_t now_us,
    StrongholdFrameReport *report);

#endif
