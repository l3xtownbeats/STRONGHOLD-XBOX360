#ifndef STRONGHOLD_MAIN_MENU_MESH_H
#define STRONGHOLD_MAIN_MENU_MESH_H

#include <stdbool.h>
#include <stdint.h>

enum {
    STRONGHOLD_MAIN_MENU_CANVAS_WIDTH = 1024,
    STRONGHOLD_MAIN_MENU_CANVAS_HEIGHT = 768
};

typedef struct {
    float x;
    float y;
    float u;
    float v;
} StrongholdMainMenuVertex;

/*
 * Build a six-vertex, top-left-origin quad for a source-authored menu button.
 * The 1024x768 canvas is uniformly fitted into the output display with
 * letterboxing; texture coordinates address the packed GM1 SHBE atlas.
 */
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
    StrongholdMainMenuVertex vertices[6]);

#endif
