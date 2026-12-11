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
    assert(report.median_frame_us == 17000u);
    assert(report.p95_frame_us == 17000u);
    assert(report.p99_frame_us == 17000u);

    /* A mixed 100-frame window checks nearest-rank p50, p95 and p99. */
    stronghold_frame_profile_init(&profile, 0u);
    uint64_t now = 0u;
    for (uint32_t i = 0u; i < 95u; ++i) {
        now += 9000u;
        assert(!stronghold_frame_profile_record(&profile, now, &report));
    }
    for (uint32_t i = 0u; i < 3u; ++i) {
        now += 19000u;
        assert(!stronghold_frame_profile_record(&profile, now, &report));
    }
    now += 43000u;
    assert(!stronghold_frame_profile_record(&profile, now, &report));
    now += 45000u;
    assert(stronghold_frame_profile_record(&profile, now, &report));
    assert(report.frames == 100u);
    assert(report.median_frame_us == 10000u);
    assert(report.p95_frame_us == 10000u);
    assert(report.p99_frame_us == 44000u);
    assert(report.max_frame_us == 45000u);
    assert(report.freezes_gt_50ms == 0u);

    /* Long-frame overflow is bucketed, while max_frame_us stays exact. */
    stronghold_frame_profile_init(&profile, 0u);
    assert(stronghold_frame_profile_record(&profile, 1000001u, &report));
    assert(report.frames == 1u);
    assert(report.median_frame_us == 1000000u);
    assert(report.p95_frame_us == 1000000u);
    assert(report.p99_frame_us == 1000000u);
    assert(report.max_frame_us == 1000001u);
    assert(report.freezes_gt_50ms == 1u);

    assert(!stronghold_frame_profile_record(&profile, 1u, &report));
    puts("PASS: fixed-cost frame profiler reports FPS, p50/p95/p99 and >50ms freezes");
    return 0;
}
