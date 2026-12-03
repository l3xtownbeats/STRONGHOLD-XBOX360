#ifndef STRONGHOLD_CAMERA_H
#define STRONGHOLD_CAMERA_H
#include <stdint.h>
typedef struct { int32_t x,y,remainder_x,remainder_y; } StrongholdCamera;
void stronghold_camera_step(StrongholdCamera*,int32_t,int32_t,int32_t,int32_t,int32_t);
void stronghold_camera_center(StrongholdCamera*,int32_t,int32_t);
#endif
