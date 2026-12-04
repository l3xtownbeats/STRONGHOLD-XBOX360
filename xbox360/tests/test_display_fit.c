#include "display_fit.h"

#include <assert.h>
#include <stdint.h>

static void near(float actual, float expected)
{
    assert(actual > expected - 0.0001f);
    assert(actual < expected + 0.0001f);
}

int main(void)
{
    StrongholdDisplayFit fit = { 0 };

    /* 4:3 artwork on 16:9 720p: 960x720 image area, 160px side bars. */
    assert(stronghold_display_fit_compute(640u, 480u, 1280u, 720u, &fit));
    near(fit.half_width, 0.75f);
    near(fit.half_height, 1.0f);

    /* 16:9 artwork fills the Xenos framebuffer without geometric distortion. */
    assert(stronghold_display_fit_compute(1920u, 1080u, 1280u, 720u, &fit));
    near(fit.half_width, 1.0f);
    near(fit.half_height, 1.0f);

    /* Original 16:10 SH1_Back retains its aspect ratio and vertical coverage. */
    assert(stronghold_display_fit_compute(1920u, 1200u, 1280u, 720u, &fit));
    near(fit.half_width, 0.9f);
    near(fit.half_height, 1.0f);

    /* Portrait artwork is letterboxed top/bottom, never stretched. */
    assert(stronghold_display_fit_compute(720u, 1280u, 1280u, 720u, &fit));
    near(fit.half_width, 0.31640625f);
    near(fit.half_height, 1.0f);

    fit.half_width = 0.25f;
    fit.half_height = 0.5f;
    const StrongholdDisplayFit before = fit;
    assert(!stronghold_display_fit_compute(0u, 480u, 1280u, 720u, &fit));
    assert(!stronghold_display_fit_compute(640u, 480u, 32u, 720u, &fit));
    assert(!stronghold_display_fit_compute(640u, 480u, 1280u, 5000u, &fit));
    assert(!stronghold_display_fit_compute(640u, 480u, 1280u, 720u, 0));
    assert(fit.half_width == before.half_width);
    assert(fit.half_height == before.half_height);
    return 0;
}
