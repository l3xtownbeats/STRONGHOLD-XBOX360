#include "frame_profile.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    assert(stronghold_frame_ticks_to_us(1995u) == 4u);
    assert(stronghold_frame_ticks_to_us(498750000u) == 1000000u);

    StrongholdFrameProfile profile;
    StrongholdFrameReport report = {0};
    stronghold_frame_profile_init(&profile, 100u);

    for (uint32_t i = 1u; i <= 60u; ++i) {
        const uint64_t now = 100u + (uint64_t)i * 16667u;
        const bool ready = stronghold_frame_profile_record(&profile, now, &report);
        if (i < 60u)
            assert(!ready);
        else
            assert(ready);
    }
    assert(report.frames == 60u);
    assert(report.fps_milli >= 59900u && report.fps_milli <= 60100u);
    assert(report.freezes_gt_50ms == 0u);
    assert(report.max_frame_us == 16667u);
    assert(report.p95_frame_us == 16667u);
    assert(report.p99_frame_us == 16667u);

    stronghold_frame_profile_init(&profile, 0u);
    assert(!stronghold_frame_profile_record(&profile, 50001u, &report));
    assert(stronghold_frame_profile_record(&profile, 1000001u, &report));
    assert(report.frames == 2u);
    assert(report.freezes_gt_50ms == 2u);
    assert(report.max_frame_us == 950000u);
    /* Percentiles are histogram upper bounds; the final overflow bucket is
     * UINT32_MAX. Exact outlier timing remains available in max_frame_us. */
    assert(report.p95_frame_us == UINT32_MAX);
    assert(report.p99_frame_us == UINT32_MAX);

    /* Seed a deterministic mixed-window histogram to exercise tail buckets. */
    stronghold_frame_profile_init(&profile, 0u);
    profile.last_frame_us = 1000000u;
    profile.frames = 100u;
    profile.frame_time_sum_us = 1700000u;
    profile.max_frame_us = 42000u;
    profile.frame_time_buckets[3] = 94u; /* <=16.667 ms */
    profile.frame_time_buckets[5] = 4u;  /* <=33.333 ms */
    profile.frame_time_buckets[6] = 2u;  /* <=50 ms */
    assert(stronghold_frame_profile_record(&profile, 1000000u, &report));
    assert(report.p95_frame_us == 33333u);
    assert(report.p99_frame_us == 50000u);

    assert(!stronghold_frame_profile_record(&profile, 1u, &report));
    puts("PASS: fixed-cost frame profiler reports FPS and >50ms freezes");
    return 0;
}
