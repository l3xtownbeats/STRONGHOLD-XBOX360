#include "display_fit.h"

bool stronghold_display_fit_compute(
    uint32_t image_width,
    uint32_t image_height,
    uint32_t screen_width,
    uint32_t screen_height,
    StrongholdDisplayFit *fit)
{
    if (fit == 0 || image_width == 0u || image_height == 0u ||
        image_width > 8192u || image_height > 8192u ||
        screen_width < 64u || screen_height < 64u ||
        screen_width > 4096u || screen_height > 4096u)
        return false;

    const float image_aspect = (float)image_width / (float)image_height;
    const float screen_aspect = (float)screen_width / (float)screen_height;
    StrongholdDisplayFit candidate = { 1.0f, 1.0f };

    if (image_aspect > screen_aspect)
        candidate.half_height = screen_aspect / image_aspect;
    else
        candidate.half_width = image_aspect / screen_aspect;

    if (candidate.half_width <= 0.0f || candidate.half_width > 1.0f ||
        candidate.half_height <= 0.0f || candidate.half_height > 1.0f)
        return false;

    *fit = candidate;
    return true;
}
