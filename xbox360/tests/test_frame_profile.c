#include "frame_profile.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    assert(stronghold_frame_ticks_to_us(1995u) == 4u);
    assert(stronghold_frame_ticks_to_us(498750000u) == 1000000u);
    assert(stronghold_frame_stage_name(STRONGHOLD_FRAME_STAGE_INPUT)[0] == 'i');
    assert(stronghold_frame_stage_name((StrongholdFrameStage)99)[0] == 'i');

    StrongholdFrameProfile profile;
    StrongholdFrameReport report = {0};
    stronghold_frame_profile_init(&profile, 100u);
    stronghold_frame_profile_stage_record(&profile, STRONGHOLD_FRAME_STAGE_INPUT, 120u);
    stronghold_frame_profile_stage_record(&profile, STRONGHOLD_FRAME_STAGE_INPUT, 80u);
    stronghold_frame_profile_stage_record(&profile, STRONGHOLD_FRAME_STAGE_DRAW_RESOLVE, 900u);
    stronghold_frame_profile_stage_record(&profile, STRONGHOLD_FRAME_STAGE_FRAME_PACING, UINT64_MAX);
    stronghold_frame_profile_stage_record(&profile, (StrongholdFrameStage)99, 1234u);

    for (uint32_t i = 1u; i <= 60u; ++i) {
        const uint64_t now = 100u + (uint64_t)i * 16667u;
        const bool ready = stronghold_frame_profile_record(&profile, now, &report);
        if (i < 60u) assert(!ready); else assert(ready);
    }
    assert(report.frames == 60u);
    assert(report.fps_milli >= 59900u && report.fps_milli <= 60100u);
    assert(report.freezes_gt_50ms == 0u);
    assert(report.max_frame_us == 16667u);
    assert(report.stages[STRONGHOLD_FRAME_STAGE_INPUT].samples == 2u);
    assert(report.stages[STRONGHOLD_FRAME_STAGE_INPUT].average_us == 100u);
    assert(report.stages[STRONGHOLD_FRAME_STAGE_INPUT].max_us == 120u);
    assert(report.stages[STRONGHOLD_FRAME_STAGE_DRAW_RESOLVE].average_us == 900u);
    assert(report.stages[STRONGHOLD_FRAME_STAGE_FRAME_PACING].max_us == UINT32_MAX);
    assert(report.stages[STRONGHOLD_FRAME_STAGE_FRAME_PACING].average_us == UINT32_MAX);

    /* A second window must not inherit the previous stage samples. */
    stronghold_frame_profile_stage_record(&profile, STRONGHOLD_FRAME_STAGE_GUEST_UPLOAD, 250u);
    stronghold_frame_profile_init(&profile, 0u);
    assert(!stronghold_frame_profile_record(&profile, 50001u, &report));
    stronghold_frame_profile_stage_record(&profile, STRONGHOLD_FRAME_STAGE_PRESENT_WAIT, 700u);
    assert(stronghold_frame_profile_record(&profile, 1000001u, &report));
    assert(report.frames == 2u);
    assert(report.freezes_gt_50ms == 2u);
    assert(report.max_frame_us == 950000u);
    assert(report.stages[STRONGHOLD_FRAME_STAGE_PRESENT_WAIT].samples == 1u);
    assert(report.stages[STRONGHOLD_FRAME_STAGE_PRESENT_WAIT].average_us == 700u);
    assert(!stronghold_frame_profile_record(&profile, 1u, &report));
    puts("PASS: fixed-cost frame/stage profiler reports FPS, bottlenecks and >50ms freezes");
    return 0;
}
