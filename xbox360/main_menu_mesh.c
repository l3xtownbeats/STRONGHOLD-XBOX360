#include "main_menu_mesh.h"

#include <stddef.h>

bool stronghold_main_menu_quad_build(
    uint32_t screen_width,
    uint32_t screen_height,
    uint16_t canvas_x,
    uint16_t canvas_y,
    uint16_t frame_width,
    uint16_t frame_height,
    uint16_t atlas_x,
    uint16_t atlas_y,
    uint32_t atlas_width,
    uint32_t atlas_height,
    StrongholdMainMenuVertex vertices[6])
{
    if (vertices == NULL || screen_width == 0u || screen_height == 0u ||
        frame_width == 0u || frame_height == 0u ||
        atlas_width == 0u || atlas_height == 0u ||
        (uint32_t)canvas_x + frame_width > STRONGHOLD_MAIN_MENU_CANVAS_WIDTH ||
        (uint32_t)canvas_y + frame_height > STRONGHOLD_MAIN_MENU_CANVAS_HEIGHT ||
        (uint32_t)atlas_x + frame_width > atlas_width ||
        (uint32_t)atlas_y + frame_height > atlas_height)
        return false;

    const float sx = (float)screen_width /
        (float)STRONGHOLD_MAIN_MENU_CANVAS_WIDTH;
    const float sy = (float)screen_height /
        (float)STRONGHOLD_MAIN_MENU_CANVAS_HEIGHT;
    const float scale = sx < sy ? sx : sy;
    const float viewport_width =
        (float)STRONGHOLD_MAIN_MENU_CANVAS_WIDTH * scale;
    const float viewport_height =
        (float)STRONGHOLD_MAIN_MENU_CANVAS_HEIGHT * scale;
    const float offset_x = ((float)screen_width - viewport_width) * 0.5f;
    const float offset_y = ((float)screen_height - viewport_height) * 0.5f;

    const float left = offset_x + (float)canvas_x * scale;
    const float top = offset_y + (float)canvas_y * scale;
    const float right = left + (float)frame_width * scale;
    const float bottom = top + (float)frame_height * scale;

    const float x0 = 2.0f * left / (float)screen_width - 1.0f;
    const float x1 = 2.0f * right / (float)screen_width - 1.0f;
    const float y0 = 1.0f - 2.0f * top / (float)screen_height;
    const float y1 = 1.0f - 2.0f * bottom / (float)screen_height;

    const float u0 = (float)atlas_x / (float)atlas_width;
    const float v0 = (float)atlas_y / (float)atlas_height;
    const float u1 = (float)((uint32_t)atlas_x + frame_width) /
                     (float)atlas_width;
    const float v1 = (float)((uint32_t)atlas_y + frame_height) /
                     (float)atlas_height;

    vertices[0] = (StrongholdMainMenuVertex){ x0, y0, u0, v0 };
    vertices[1] = (StrongholdMainMenuVertex){ x1, y0, u1, v0 };
    vertices[2] = (StrongholdMainMenuVertex){ x0, y1, u0, v1 };
    vertices[3] = (StrongholdMainMenuVertex){ x0, y1, u0, v1 };
    vertices[4] = (StrongholdMainMenuVertex){ x1, y0, u1, v0 };
    vertices[5] = (StrongholdMainMenuVertex){ x1, y1, u1, v1 };
    return true;
}
