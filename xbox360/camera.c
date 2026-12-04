#include "camera.h"

static int32_t clamp_axis(int32_t value, int32_t maximum)
{
    return value < 0 ? 0 : (value > maximum ? maximum : value);
}

static int32_t clamp_input_axis(int32_t axis)
{
    if (axis < -1000)
        return -1000;
    if (axis > 1000)
        return 1000;
    return axis;
}

static void step_axis(
    int32_t *position,
    int32_t *remainder,
    int32_t axis,
    int32_t speed,
    int32_t maximum)
{
    const int32_t input = clamp_input_axis(axis);
    const int64_t accumulated =
        (int64_t)*remainder + (int64_t)input * (int64_t)speed;
    const int64_t delta = accumulated / 1000;
    const int64_t fraction = accumulated % 1000;
    const int64_t next = (int64_t)*position + delta;

    if (next < 0) {
        *position = 0;
        *remainder = 0;
    } else if (next > maximum) {
        *position = maximum;
        *remainder = 0;
    } else {
        *position = (int32_t)next;
        *remainder = (int32_t)fraction;
    }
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

    step_axis(&camera->x, &camera->remainder_x, axis_x, speed, max_x);
    step_axis(&camera->y, &camera->remainder_y, axis_y, speed, max_y);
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

void stronghold_camera_zoom_step(
    StrongholdCamera *camera, int32_t axis, int32_t speed_q16_per_frame)
{
    if (camera == 0 || speed_q16_per_frame <= 0)
        return;
    if (camera->zoom_q16 == 0)
        camera->zoom_q16 = STRONGHOLD_CAMERA_ZOOM_ONE_Q16;
    if (axis < -1000)
        axis = -1000;
    else if (axis > 1000)
        axis = 1000;

    const int64_t scaled =
        (int64_t)axis * (int64_t)speed_q16_per_frame + camera->zoom_remainder;
    const int64_t delta = scaled / 1000;
    camera->zoom_remainder = (int32_t)(scaled % 1000);
    const int64_t next = (int64_t)camera->zoom_q16 + delta;

    if (next < STRONGHOLD_CAMERA_ZOOM_MIN_Q16) {
        camera->zoom_q16 = STRONGHOLD_CAMERA_ZOOM_MIN_Q16;
        camera->zoom_remainder = 0;
    } else if (next > STRONGHOLD_CAMERA_ZOOM_MAX_Q16) {
        camera->zoom_q16 = STRONGHOLD_CAMERA_ZOOM_MAX_Q16;
        camera->zoom_remainder = 0;
    } else {
        camera->zoom_q16 = (int32_t)next;
    }
}

void stronghold_camera_zoom_reset(StrongholdCamera *camera)
{
    if (camera == 0)
        return;
    camera->zoom_q16 = STRONGHOLD_CAMERA_ZOOM_ONE_Q16;
    camera->zoom_remainder = 0;
}
