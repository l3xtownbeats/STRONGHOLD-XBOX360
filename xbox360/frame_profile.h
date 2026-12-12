#ifndef STRONGHOLD_FRAME_PROFILE_H
#define STRONGHOLD_FRAME_PROFILE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    /* 0..999 are 1 ms buckets; bucket 1000 records frames >= 1000 ms. */
    STRONGHOLD_FRAME_PROFILE_HISTOGRAM_BUCKETS = 1001u,
    STRONGHOLD_FRAME_PROFILE_OVERFLOW_BUCKET = 1000u
};

typedef struct {
    uint64_t window_start_us;
    uint64_t last_frame_us;
    uint64_t frame_time_sum_us;
    uint32_t frames;
    uint32_t freezes_gt_50ms;
    uint32_t max_frame_us;
    uint32_t frame_time_histogram[STRONGHOLD_FRAME_PROFILE_HISTOGRAM_BUCKETS];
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
} StrongholdFrameReport;

uint64_t stronghold_frame_ticks_to_us(uint64_t ticks);

void stronghold_frame_profile_init(StrongholdFrameProfile *profile, uint64_t now_us);

/* Returns true once a complete >=1-second window is available. */
bool stronghold_frame_profile_record(
    StrongholdFrameProfile *profile,
    uint64_t now_us,
    StrongholdFrameReport *report);

#endif
