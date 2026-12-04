#include "rts_world.h"
#include "map_rts_facts.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    uint16_t fault_x;
    uint16_t fault_y;
    uint32_t fault_flag;
    uint16_t height_delta;
    uint32_t known_mask;
    bool fail_query;
} Fixture;

static bool query_cell(void *context, uint16_t x, uint16_t y,
                       StrongholdRtsCellFacts *facts)
{
    Fixture *fixture = (Fixture *)context;
    if (fixture == NULL || facts == NULL || fixture->fail_query)
        return false;
    facts->terrain_height =
        (x == fixture->fault_x && y == fixture->fault_y)
            ? fixture->height_delta : 10u;
    facts->flags = (x == fixture->fault_x && y == fixture->fault_y)
        ? fixture->fault_flag : 0u;
    facts->known_mask = fixture->known_mask;
    return true;
}

static StrongholdRtsWorldPoint point_at(uint16_t x, uint16_t y)
{
    StrongholdRtsInputState state;
    stronghold_rts_input_init(&state, 0, 0,
        (int32_t)x * 32 * 65536, (int32_t)y * 32 * 65536);
    state.mode = STRONGHOLD_RTS_BUILD;
    StrongholdRtsWorldPoint point;
    assert(stronghold_rts_world_from_focus(&state, &point));
    return point;
}

static void test_focus_world_and_projection(void)
{
    StrongholdRtsWorldPoint point = point_at(200u, 200u);
    assert(point.valid);
    assert(point.world_x == 6400 && point.world_y == 6400);
    assert(point.serialized_tile < 80400u);
    StrongholdRtsWorldPoint forged = point;
    ++forged.serialized_tile;
    const StrongholdRtsBuildFootprint one_cell = {1u, 1u, 0u, 0u};
    Fixture forged_fixture = {
        .fault_x = UINT16_MAX, .fault_y = UINT16_MAX,
        .known_mask = STRONGHOLD_RTS_CELL_FACT_REQUIRED
    };
    assert(stronghold_rts_build_validate(
        &forged, &one_cell, query_cell, &forged_fixture, NULL) ==
        STRONGHOLD_RTS_BUILD_INVALID_ARGUMENT);

    StrongholdRtsInputState state;
    stronghold_rts_input_init(&state, 200 * 32 * 65536, 200 * 32 * 65536,
        200 * 32 * 65536, 200 * 32 * 65536);
    state.mode = STRONGHOLD_RTS_BUILD;
    StrongholdRtsFocusRect rect;
    assert(stronghold_rts_focus_project(
        &state, 0, 0, 1280u, 720u, 16u, 8u, 65536u, &rect));
    assert(rect.screen_x == 640 && rect.screen_y == 360);
    assert(rect.left == 624 && rect.right == 656);
    assert(rect.top == 352 && rect.bottom == 368);
    assert(rect.visible);
    assert(!stronghold_rts_focus_project(
        &state, 0, 0, 1280u, 720u, 16u, 8u, 0xFFFFFFFFu, &rect));

    state.mode = STRONGHOLD_RTS_IDLE;
    assert(!stronghold_rts_world_from_focus(&state, &point));
    assert(!stronghold_rts_focus_project(
        &state, 0, 0, 1280u, 720u, 16u, 8u, 65536u, &rect));
}

static void test_build_validation(void)
{
    const StrongholdRtsWorldPoint point = point_at(200u, 200u);
    const StrongholdRtsBuildFootprint fp = {2u, 2u, 0u, 2u};
    Fixture fixture = {.fault_x = UINT16_MAX, .fault_y = UINT16_MAX,
        .known_mask = STRONGHOLD_RTS_CELL_FACT_REQUIRED};
    const StrongholdRtsWorldPoint inactive = {0};
    assert(stronghold_rts_build_validate(
        &inactive, &fp, query_cell, &fixture, NULL) ==
        STRONGHOLD_RTS_BUILD_FOCUS_INACTIVE);
    uint32_t failed = UINT32_MAX;

    assert(stronghold_rts_build_validate(
        &point, &fp, query_cell, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_VALID);

    fixture.fault_x = 201u; fixture.fault_y = 201u;
    fixture.fault_flag = STRONGHOLD_RTS_CELL_WATER;
    assert(stronghold_rts_build_validate(
        &point, &fp, query_cell, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_WATER);
    assert(failed != UINT32_MAX);

    fixture.fault_flag = STRONGHOLD_RTS_CELL_BLOCKED;
    assert(stronghold_rts_build_validate(
        &point, &fp, query_cell, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_BLOCKED);
    fixture.fault_flag = STRONGHOLD_RTS_CELL_OCCUPIED;
    assert(stronghold_rts_build_validate(
        &point, &fp, query_cell, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_OCCUPIED);
    fixture.fault_flag = STRONGHOLD_RTS_CELL_ENEMY_BUILDING;
    assert(stronghold_rts_build_validate(
        &point, &fp, query_cell, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_ENEMY_BUILDING);
    fixture.fault_flag = STRONGHOLD_RTS_CELL_ENEMY_TERRITORY;
    assert(stronghold_rts_build_validate(
        &point, &fp, query_cell, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_ENEMY_TERRITORY);

    fixture.known_mask = STRONGHOLD_RTS_CELL_FACT_TERRAIN_HEIGHT;
    assert(stronghold_rts_build_validate(
        &point, &fp, query_cell, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_MAP_DATA_UNKNOWN);
    fixture.known_mask = STRONGHOLD_RTS_CELL_FACT_REQUIRED;

    fixture.fault_flag = 0u;
    fixture.height_delta = 20u;
    assert(stronghold_rts_build_validate(
        &point, &fp, query_cell, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_SLOPE);

    fixture.height_delta = 10u;
    fixture.fail_query = true;
    assert(stronghold_rts_build_validate(
        &point, &fp, query_cell, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_MAP_DATA_UNKNOWN);
    fixture.fail_query = false;
    assert(stronghold_rts_build_validate(
        &point, &fp, NULL, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_INVALID_ARGUMENT);

    const StrongholdRtsWorldPoint edge = point_at(0u, 200u);
    const StrongholdRtsBuildFootprint wide = {1u, 2u, 0u, 255u};
    assert(stronghold_rts_build_validate(
        &edge, &wide, query_cell, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_OUTSIDE_MAP);
}

static void test_height_only_map_facts_fail_closed(void)
{
    uint8_t height_layer[STRONGHOLD_MAP_SERIALIZED_TILE_COUNT];
    memset(height_layer, 7, sizeof(height_layer));
    StrongholdMapRtsFacts map_facts = {0};
    assert(stronghold_map_rts_facts_init(
        &map_facts, STRONGHOLD_MAP_RTS_HEIGHT_SECTION_ID,
        height_layer, sizeof(height_layer), 200u));

    StrongholdRtsCellFacts facts = {0};
    assert(stronghold_map_rts_facts_query(&map_facts, 200u, 200u, &facts));
    assert(facts.terrain_height == 7u);
    assert(facts.flags == 0u);
    assert(facts.known_mask == STRONGHOLD_RTS_CELL_FACT_TERRAIN_HEIGHT);

    const StrongholdRtsWorldPoint point = point_at(200u, 200u);
    const StrongholdRtsBuildFootprint one_cell = {1u, 1u, 0u, 255u};
    uint32_t failed = UINT32_MAX;
    assert(stronghold_rts_build_validate_for_map_size(
        &point, 200u, &one_cell, stronghold_map_rts_facts_query,
        &map_facts, &failed) == STRONGHOLD_RTS_BUILD_MAP_DATA_UNKNOWN);
    assert(failed != UINT32_MAX);
    assert(!stronghold_map_rts_facts_query(&map_facts, 99u, 200u, &facts));
    assert(!stronghold_map_rts_facts_init(
        &map_facts, 1005u, height_layer, sizeof(height_layer), 200u));
    assert(!stronghold_map_rts_facts_init(
        &map_facts, STRONGHOLD_MAP_RTS_HEIGHT_SECTION_ID,
        height_layer, sizeof(height_layer), 250u));
}

static void test_map_size_aware_focus_and_footprint(void)
{
    StrongholdRtsInputState state;
    stronghold_rts_input_init(&state, 0, 0,
        200 * 32 * 65536, 200 * 32 * 65536);
    state.mode = STRONGHOLD_RTS_BUILD;

    StrongholdRtsWorldPoint point;
    assert(stronghold_rts_world_from_focus_for_map_size(
        &state, 200u, &point));
    assert(point.tile_x == 200u && point.tile_y == 200u);

    state.focus_x_fp = 99 * 32 * 65536;
    assert(!stronghold_rts_world_from_focus_for_map_size(
        &state, 200u, &point));
    assert(!stronghold_rts_world_from_focus_for_map_size(
        &state, 250u, &point));

    /* A building footprint may not spill past the 200x200 mission square. */
    state.focus_x_fp = 299 * 32 * 65536;
    assert(stronghold_rts_world_from_focus_for_map_size(
        &state, 200u, &point));
    const StrongholdRtsBuildFootprint two_wide = {2u, 1u, 0u, 255u};
    Fixture fixture = {.fault_x = UINT16_MAX, .fault_y = UINT16_MAX,
        .known_mask = STRONGHOLD_RTS_CELL_FACT_REQUIRED};
    uint32_t failed = UINT32_MAX;
    assert(stronghold_rts_build_validate_for_map_size(
        &point, 200u, &two_wide, query_cell, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_OUTSIDE_MAP);

    assert(stronghold_rts_build_validate_for_map_size(
        &point, 400u, &two_wide, query_cell, &fixture, &failed) ==
        STRONGHOLD_RTS_BUILD_VALID);
}

static void test_full_map_screen_cursor_roundtrip(void)
{
    const int32_t camera_world_fp = 200 * 32 * 65536;
    const int32_t viewport_width = 16000;
    const int32_t viewport_height = 8000;
    const uint16_t half_tile_width = 16u;
    const uint16_t half_tile_height = 8u;

    for (uint32_t serialized = 0u;
         serialized < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT;
         ++serialized) {
        StrongholdMapTilePosition map_position;
        assert(stronghold_map_tile_position(serialized, &map_position));

        StrongholdRtsInputState state;
        stronghold_rts_input_init(
            &state, camera_world_fp, camera_world_fp,
            (int32_t)map_position.tile_x * 32 * 65536,
            (int32_t)map_position.tile_y * 32 * 65536);
        state.mode = STRONGHOLD_RTS_BUILD;

        StrongholdRtsFocusRect projected;
        assert(stronghold_rts_focus_project_for_map_size(
            &state, 400u, 0, 0,
            (uint32_t)viewport_width, (uint32_t)viewport_height,
            half_tile_width, half_tile_height,
            65536u, &projected));
        assert(projected.screen_x >= 0 &&
               projected.screen_x < viewport_width);
        assert(projected.screen_y >= 0 &&
               projected.screen_y < viewport_height);

        StrongholdRtsWorldPoint picked;
        assert(stronghold_rts_world_from_screen_for_map_size(
            &state, 400u, 0, 0,
            (uint32_t)viewport_width, (uint32_t)viewport_height,
            projected.screen_x, projected.screen_y,
            half_tile_width, half_tile_height,
            65536u, &picked));
        assert(picked.valid);
        assert(picked.serialized_tile == serialized);
        assert(picked.tile_x == map_position.tile_x);
        assert(picked.tile_y == map_position.tile_y);
        assert(picked.world_x == (int32_t)map_position.tile_x * 32);
        assert(picked.world_y == (int32_t)map_position.tile_y * 32);
    }
}

static void test_screen_cursor_rejects_invalid_context(void)
{
    /* Asymmetric camera offsets and non-1x zoom must invert exactly as well. */
    StrongholdRtsInputState moving_camera;
    stronghold_rts_input_init(
        &moving_camera, 123 * 32 * 65536, 277 * 32 * 65536,
        350 * 32 * 65536, 150 * 32 * 65536);
    moving_camera.mode = STRONGHOLD_RTS_BUILD;
    StrongholdRtsFocusRect moving_rect;
    assert(stronghold_rts_focus_project_for_map_size(
        &moving_camera, 400u, 0, 0, 26000u, 13000u,
        16u, 8u, 81920u, &moving_rect));
    StrongholdRtsWorldPoint moving_pick;
    assert(stronghold_rts_world_from_screen_for_map_size(
        &moving_camera, 400u, 0, 0, 26000u, 13000u,
        moving_rect.screen_x, moving_rect.screen_y,
        16u, 8u, 81920u, &moving_pick));
    assert(moving_pick.tile_x == 350u && moving_pick.tile_y == 150u);
    uint32_t expected_serialized = 0u;
    assert(stronghold_map_tile_index_from_xy(
        350u, 150u, &expected_serialized));
    assert(moving_pick.serialized_tile == expected_serialized);

    StrongholdRtsInputState state;
    stronghold_rts_input_init(&state, 0, 0,
        200 * 32 * 65536, 200 * 32 * 65536);
    state.mode = STRONGHOLD_RTS_BUILD;
    StrongholdRtsWorldPoint point;

    assert(!stronghold_rts_world_from_screen_for_map_size(
        &state, 200u, 0, 0, 1280u, 720u,
        -1, 360, 16u, 8u, 65536u, &point));
    assert(!point.valid);

    assert(!stronghold_rts_world_from_screen_for_map_size(
        &state, 200u, 0, 0, 1280u, 720u,
        640, 360, 16u, 8u, 0u, &point));
    assert(!point.valid);

    assert(!stronghold_rts_world_from_screen_for_map_size(
        &state, 250u, 0, 0, 1280u, 720u,
        640, 360, 16u, 8u, 65536u, &point));
    assert(!point.valid);

    state.mode = STRONGHOLD_RTS_IDLE;
    assert(!stronghold_rts_world_from_screen_for_map_size(
        &state, 400u, 0, 0, 1280u, 720u,
        640, 360, 16u, 8u, 65536u, &point));
    assert(!point.valid);
}


int main(void)
{
    test_focus_world_and_projection();
    test_full_map_screen_cursor_roundtrip();
    test_screen_cursor_rejects_invalid_context();
    test_height_only_map_facts_fail_closed();
    test_map_size_aware_focus_and_footprint();
    test_build_validation();
    puts("RTS world focus/projection/build validation tests: PASS");
    return 0;
}
