#include "map_projection.h"
#include "camera.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

int main(void)
{
    StrongholdMapPixel p;
    assert(stronghold_map_project_tile(200, 200, 16, 8, 640, 40, &p));
    assert(p.x == 640 && p.y == 3240);
    assert(!stronghold_map_project_tile(400, 0, 16, 8, 640, 40, &p));
    assert(!stronghold_map_project_tile(0, 400, 16, 8, 640, 40, &p));
    assert(stronghold_map_project_vertex(400, 0, 16, 8, 640, 40, &p));
    assert(p.x == 7040 && p.y == 3240);
    assert(stronghold_map_project_vertex(0, 400, 16, 8, 640, 40, &p));
    assert(p.x == -5760 && p.y == 3240);
    assert(!stronghold_map_project_vertex(401, 0, 16, 8, 0, 0, &p));
    assert(!stronghold_map_project_tile(0, 0, 0, 8, 0, 0, &p));
    assert(!stronghold_map_project_vertex(400, 400, 65535, 65535,
                                          INT_MAX, INT_MAX, &p));

    StrongholdCamera c = {0};
    stronghold_camera_step(&c, 500, -250, 10, 100, 100);
    assert(c.x == 5 && c.y == 0 && c.remainder_x == 0 && c.remainder_y == 0);
    stronghold_camera_step(&c, 1000, 1000, 10, 100, 100);
    assert(c.x == 15 && c.y == 10);
    stronghold_camera_center(&c, 101, 81);
    assert(c.x == 50 && c.y == 40 && c.remainder_x == 0 && c.remainder_y == 0);

    stronghold_camera_zoom_reset(&c);
    for (int i = 0; i < 1000; ++i)
        stronghold_camera_zoom_step(&c, 1, 128);
    assert(c.zoom_q16 == STRONGHOLD_CAMERA_ZOOM_ONE_Q16 + 128);
    stronghold_camera_zoom_step(&c, 1000, 256);
    stronghold_camera_zoom_step(&c, -1000, 256);
    assert(c.zoom_q16 == STRONGHOLD_CAMERA_ZOOM_ONE_Q16 + 128);
    c.zoom_q16 = STRONGHOLD_CAMERA_ZOOM_MIN_Q16;
    stronghold_camera_zoom_step(&c, -1000, 4096);
    assert(c.zoom_q16 == STRONGHOLD_CAMERA_ZOOM_MIN_Q16 && c.zoom_remainder == 0);
    c.zoom_q16 = STRONGHOLD_CAMERA_ZOOM_MAX_Q16;
    stronghold_camera_zoom_step(&c, 1000, 4096);
    assert(c.zoom_q16 == STRONGHOLD_CAMERA_ZOOM_MAX_Q16 && c.zoom_remainder == 0);
    puts("PASS: tile [0,399], vertex [0,400], fixed-point camera and continuous zoom");
    return 0;
}
