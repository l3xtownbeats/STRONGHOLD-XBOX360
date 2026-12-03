#include "camera.h"

static int32_t clamp_axis(int32_t value, int32_t maximum)
{
    return value < 0 ? 0 : (value > maximum ? maximum : value);
}

void stronghold_camera_step(
    StrongholdCamera *camera, int32_t axis_x, int32_t axis_y,
    int32_t speed, int32_t max_x, int32_t max_y)
{
    if (camera == 0)
        return;
    if (speed < 0)
        speed = 0;
    if (max_x < 0)
        max_x = 0;
    if (max_y < 0)
        max_y = 0;

    camera->remainder_x += axis_x * speed;
    camera->remainder_y += axis_y * speed;
    camera->x += camera->remainder_x / 1000;
    camera->y += camera->remainder_y / 1000;
    camera->remainder_x %= 1000;
    camera->remainder_y %= 1000;

    const int32_t old_x = camera->x;
    const int32_t old_y = camera->y;
    camera->x = clamp_axis(old_x, max_x);
    camera->y = clamp_axis(old_y, max_y);
    if (camera->x != old_x)
        camera->remainder_x = 0;
    if (camera->y != old_y)
        camera->remainder_y = 0;
}

void stronghold_camera_center(StrongholdCamera *camera, int32_t max_x, int32_t max_y)
{
    if (camera == 0)
        return;
    if (max_x < 0)
        max_x = 0;
    if (max_y < 0)
        max_y = 0;
    camera->x = max_x / 2;
    camera->y = max_y / 2;
    camera->remainder_x = 0;
    camera->remainder_y = 0;
}
