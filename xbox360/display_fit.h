#ifndef STRONGHOLD_DISPLAY_FIT_H
#define STRONGHOLD_DISPLAY_FIT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float half_width;
    float half_height;
} StrongholdDisplayFit;

/* Aspect-preserving clip-space rectangle; unused area becomes letterbox bars. */
bool stronghold_display_fit_compute(
    uint32_t image_width,
    uint32_t image_height,
    uint32_t screen_width,
    uint32_t screen_height,
    StrongholdDisplayFit *fit);

#endif
