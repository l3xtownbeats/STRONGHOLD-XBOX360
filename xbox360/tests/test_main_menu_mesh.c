#include "main_menu_mesh.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

static void near(float actual, float expected)
{
    assert(fabsf(actual - expected) < 0.00001f);
}

static void test_1024x768_exact_canvas_and_uvs(void)
{
    StrongholdMainMenuVertex v[6] = {0};
    assert(stronghold_main_menu_quad_build(
        1024u, 768u, 123u, 515u, 180u, 180u,
        1u, 1u, 1001u, 544u, v));
    near(v[0].x, 2.0f * 123.0f / 1024.0f - 1.0f);
    near(v[0].y, 1.0f - 2.0f * 515.0f / 768.0f);
    near(v[1].x, 2.0f * 303.0f / 1024.0f - 1.0f);
    near(v[2].y, 1.0f - 2.0f * 695.0f / 768.0f);
    near(v[0].u, 1.0f / 1001.0f);
    near(v[0].v, 1.0f / 544.0f);
    near(v[1].u, 181.0f / 1001.0f);
    near(v[2].v, 181.0f / 544.0f);
    assert(v[2].x == v[3].x && v[2].y == v[3].y);
    assert(v[1].x == v[4].x && v[1].y == v[4].y);
}

static void test_1280x720_letterboxes_source_canvas(void)
{
    StrongholdMainMenuVertex v[6] = {0};
    assert(stronghold_main_menu_quad_build(
        1280u, 720u, 123u, 515u, 180u, 180u,
        1u, 1u, 1001u, 544u, v));
    /* 1024x768 fitted to 1280x720 gives 960x720 with 160px side bars. */
    near(v[0].x, 2.0f * (160.0f + 123.0f * 0.9375f) / 1280.0f - 1.0f);
    near(v[0].y, 1.0f - 2.0f * (515.0f * 0.9375f) / 720.0f);
    near(v[1].x, 2.0f * (160.0f + 303.0f * 0.9375f) / 1280.0f - 1.0f);
}

static void test_invalid_geometry_and_atlas_ranges_fail(void)
{
    StrongholdMainMenuVertex v[6] = {0};
    assert(!stronghold_main_menu_quad_build(
        0u, 720u, 0u, 0u, 10u, 10u, 0u, 0u, 100u, 100u, v));
    assert(!stronghold_main_menu_quad_build(
        1280u, 720u, 1000u, 760u, 40u, 20u,
        0u, 0u, 100u, 100u, v));
    assert(!stronghold_main_menu_quad_build(
        1280u, 720u, 0u, 0u, 180u, 180u,
        900u, 0u, 1001u, 544u, v));
    assert(!stronghold_main_menu_quad_build(
        1280u, 720u, 0u, 0u, 10u, 10u,
        0u, 0u, 100u, 100u, NULL));
}

int main(void)
{
    test_1024x768_exact_canvas_and_uvs();
    test_1280x720_letterboxes_source_canvas();
    test_invalid_geometry_and_atlas_ranges_fail();
    puts("PASS: main-menu quad placement, 16:9 fit and atlas UV bounds");
    return 0;
}
