#ifndef STRONGHOLD_CAMERA_H
#define STRONGHOLD_CAMERA_H
#include <stdint.h>

enum {
    STRONGHOLD_CAMERA_ZOOM_MIN_Q16 = 16384,
    STRONGHOLD_CAMERA_ZOOM_ONE_Q16 = 65536,
    STRONGHOLD_CAMERA_ZOOM_MAX_Q16 = 262144
};

typedef struct {
    int32_t x, y, remainder_x, remainder_y;
    int32_t zoom_q16, zoom_remainder;
} StrongholdCamera;

void stronghold_camera_step(StrongholdCamera*,int32_t,int32_t,int32_t,int32_t,int32_t);
void stronghold_camera_center(StrongholdCamera*,int32_t,int32_t);
void stronghold_camera_center_on_screen_point(StrongholdCamera*,int32_t,int32_t,uint32_t,uint32_t,int32_t,int32_t);
/* axis [-1000,1000], speed in Q16 units per frame. */
void stronghold_camera_zoom_step(StrongholdCamera*,int32_t,int32_t);
void stronghold_camera_zoom_reset(StrongholdCamera*);
#endif
