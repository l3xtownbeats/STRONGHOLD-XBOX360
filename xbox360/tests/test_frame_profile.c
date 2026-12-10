#include "frame_profile.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    assert(stronghold_frame_ticks_to_us(1995u) == 4u);
    assert(stronghold_frame_ticks_to_us(498750000u) == 1000000u);

    assert(!stronghold_gpu_clock_high_words_complete(UINT32_MAX, UINT32_MAX));
    assert(!stronghold_gpu_clock_high_words_complete(0u, UINT32_MAX));
    assert(!stronghold_gpu_clock_high_words_complete(UINT32_MAX, 0u));
    assert(stronghold_gpu_clock_high_words_complete(0u, 0u));
    /* A high-word transition is valid when the 32-bit low counter wraps. */
    assert(stronghold_gpu_clock_high_words_complete(4u, 5u));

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
    assert(report.median_frame_us == 16667u);
    assert(report.p95_frame_us == 16667u);
    assert(report.p99_frame_us == 16667u);

    stronghold_frame_profile_init(&profile, 0u);
    assert(!stronghold_frame_profile_record(&profile, 50001u, &report));
    assert(stronghold_frame_profile_record(&profile, 1000001u, &report));
    assert(report.frames == 2u);
    assert(report.freezes_gt_50ms == 2u);
    assert(report.max_frame_us == 950000u);
    assert(report.median_frame_us == 50001u);
    assert(report.p95_frame_us == 950000u);
    assert(report.p99_frame_us == 950000u);

    assert(!stronghold_frame_profile_record(&profile, 1u, &report));
    stronghold_frame_profile_init(&profile, 0u);
    for (uint32_t i = 1u; i <= 60u; ++i) {
        stronghold_frame_profile_stage_record(
            &profile, STRONGHOLD_FRAME_STAGE_INPUT, 100u + i);
        if ((i % 6u) == 0u)
            stronghold_frame_profile_stage_record(
                &profile, STRONGHOLD_FRAME_STAGE_PRESENT_BEGIN, 900u + i);
        const uint64_t now = (uint64_t)i * 16667u;
        (void)stronghold_frame_profile_record(&profile, now, &report);
    }
    const StrongholdFrameStageReport *const input =
        &report.stages[STRONGHOLD_FRAME_STAGE_INPUT];
    assert(input->samples == 60u);
    assert(input->average_us == 130u);
    assert(input->median_us == 130u);
    assert(input->p95_us == 157u);
    assert(input->p99_us == 160u);
    assert(input->max_us == 160u);
    const StrongholdFrameStageReport *const begin =
        &report.stages[STRONGHOLD_FRAME_STAGE_PRESENT_BEGIN];
    assert(begin->samples == 10u);
    assert(begin->average_us == 933u);
    assert(begin->p95_us == 960u);
    assert(strcmp(stronghold_frame_stage_name(STRONGHOLD_FRAME_STAGE_DRAW), "cpu_draw") == 0);

    /* A window retains the latest 64 values for percentiles but averages all samples. */
    stronghold_frame_profile_init(&profile, 0u);
    for (uint32_t i = 1u; i <= 65u; ++i)
        stronghold_frame_profile_stage_record(
            &profile, STRONGHOLD_FRAME_STAGE_INPUT, i);
    assert(stronghold_frame_profile_record(&profile, 1000000u, &report));
    const StrongholdFrameStageReport *const wrapped =
        &report.stages[STRONGHOLD_FRAME_STAGE_INPUT];
    assert(wrapped->samples == 65u);
    assert(wrapped->average_us == 33u);
    assert(wrapped->median_us == 33u);
    assert(wrapped->p95_us == 62u);
    assert(wrapped->p99_us == 65u);
    assert(wrapped->max_us == 65u);

    puts("PASS: frame profiler reports FPS, freeze counts, per-stage percentiles and safe GPU timestamp readiness");
    return 0;
}
