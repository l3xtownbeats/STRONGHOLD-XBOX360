#include "frame_profile.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    assert(stronghold_frame_clock_sample_complete(NULL, UINT32_MAX) == false);
    uint32_t clock_words[3] = {UINT32_MAX, UINT32_MAX, UINT32_MAX};
    assert(!stronghold_frame_clock_sample_complete(clock_words, UINT32_MAX));
    clock_words[0] = 0x12345678u;
    assert(!stronghold_frame_clock_sample_complete(clock_words, UINT32_MAX));
    clock_words[2] = 0x12345678u;
    /* Low word is still UINT32_MAX: it can be a valid counter value. */
    assert(stronghold_frame_clock_sample_complete(clock_words, UINT32_MAX));
    clock_words[1] = 0x9ABCDEF0u;
    assert(stronghold_frame_clock_sample_complete(clock_words, UINT32_MAX));
    /* The two high words may differ when the low counter wraps. */
    clock_words[2] = 0x12345679u;
    assert(stronghold_frame_clock_sample_complete(clock_words, UINT32_MAX));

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

    /* A 70-sample stage window retains the newest 64 for percentiles while
     * average/max still cover all 70 samples in the reporting window. */
    stronghold_frame_profile_init(&profile, 0u);
    for (uint32_t i = 1u; i <= 70u; ++i)
        stronghold_frame_profile_stage_record(
            &profile, STRONGHOLD_FRAME_STAGE_INPUT, i);
    for (uint32_t i = 1u; i <= 60u; ++i)
        (void)stronghold_frame_profile_record(
            &profile, (uint64_t)i * 16667u, &report);
    const StrongholdFrameStageReport *const wrapped =
        &report.stages[STRONGHOLD_FRAME_STAGE_INPUT];
    assert(wrapped->samples == 70u);
    assert(wrapped->average_us == 35u);
    assert(wrapped->median_us == 38u);
    assert(wrapped->p95_us == 67u);
    assert(wrapped->p99_us == 70u);
    assert(wrapped->max_us == 70u);

    puts("PASS: frame profiler reports FPS, freezes, exact stage percentiles and 64-sample ring wrap");
    return 0;
}
