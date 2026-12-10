#ifndef STRONGHOLD_FRAME_PROFILE_H
#define STRONGHOLD_FRAME_PROFILE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    STRONGHOLD_FRAME_STAGE_INPUT = 0,
    STRONGHOLD_FRAME_STAGE_GUEST_UPLOAD,
    STRONGHOLD_FRAME_STAGE_PRESENT_WAIT,
    STRONGHOLD_FRAME_STAGE_DRAW_RESOLVE,
    STRONGHOLD_FRAME_STAGE_PRESENT_SUBMIT,
    STRONGHOLD_FRAME_STAGE_GUEST_ACK,
    STRONGHOLD_FRAME_STAGE_FRAME_PACING,
    STRONGHOLD_FRAME_STAGE_COUNT
} StrongholdFrameStage;

typedef struct {
    uint32_t average_us;
    uint32_t max_us;
    uint32_t samples;
} StrongholdFrameStageReport;

typedef struct {
    uint64_t window_start_us;
    uint64_t last_frame_us;
    uint64_t frame_time_sum_us;
    uint32_t frames;
    uint32_t freezes_gt_50ms;
    uint32_t max_frame_us;
    uint64_t stage_time_sum_us[STRONGHOLD_FRAME_STAGE_COUNT];
    uint32_t stage_max_us[STRONGHOLD_FRAME_STAGE_COUNT];
    uint32_t stage_samples[STRONGHOLD_FRAME_STAGE_COUNT];
} StrongholdFrameProfile;

typedef struct {
    uint64_t elapsed_us;
    uint64_t fps_milli;
    uint32_t frames;
    uint32_t average_frame_us;
    uint32_t max_frame_us;
    uint32_t freezes_gt_50ms;
    StrongholdFrameStageReport stages[STRONGHOLD_FRAME_STAGE_COUNT];
} StrongholdFrameReport;

uint64_t stronghold_frame_ticks_to_us(uint64_t ticks);
const char *stronghold_frame_stage_name(StrongholdFrameStage stage);
void stronghold_frame_profile_init(StrongholdFrameProfile *profile, uint64_t now_us);
void stronghold_frame_profile_stage_record(
    StrongholdFrameProfile *profile,
    StrongholdFrameStage stage,
    uint64_t elapsed_us);
bool stronghold_frame_profile_record(
    StrongholdFrameProfile *profile,
    uint64_t now_us,
    StrongholdFrameReport *report);

#endif
