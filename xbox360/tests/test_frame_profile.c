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
        stronghold_frame_profile_add_stage(
            &profile, STRONGHOLD_FRAME_STAGE_INPUT_UPDATE, 100u + i);
        stronghold_frame_profile_add_stage(
            &profile, STRONGHOLD_FRAME_STAGE_DRAW_SUBMIT, 250u);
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
    assert(report.average_frame_us == 16667u);
    assert(report.max_frame_us == 16667u);
    assert(report.p95_frame_us == 16999u);
    assert(report.p99_frame_us == 16999u);
    assert(report.stages[STRONGHOLD_FRAME_STAGE_INPUT_UPDATE].samples == 60u);
    assert(report.stages[STRONGHOLD_FRAME_STAGE_INPUT_UPDATE].average_us == 130u);
    assert(report.stages[STRONGHOLD_FRAME_STAGE_INPUT_UPDATE].max_us == 160u);
    assert(report.stages[STRONGHOLD_FRAME_STAGE_DRAW_SUBMIT].average_us == 250u);

    stronghold_frame_profile_init(&profile, 0u);
    assert(!stronghold_frame_profile_record(&profile, 50001u, &report));
    assert(stronghold_frame_profile_record(&profile, 1000001u, &report));
    assert(report.frames == 2u);
    assert(report.freezes_gt_50ms == 2u);
    assert(report.max_frame_us == 950000u);
    assert(report.p95_frame_us == 950999u);
    assert(report.p99_frame_us == 950999u);

    assert(!stronghold_frame_profile_record(&profile, 1u, &report));
    puts("PASS: frame profiler reports FPS, p95/p99, freezes and per-stage CPU timing");
    return 0;
}
