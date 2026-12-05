#include "world_runtime.h"

#include <assert.h>
#include <stdio.h>

enum { UNIT_CAPACITY = 8, SELECTION_CAPACITY = 8, GROUP_CAPACITY = 4 };

typedef struct {
    StrongholdWorldRuntime world;
    uint32_t ids[UNIT_CAPACITY];
    uint16_t x[UNIT_CAPACITY], y[UNIT_CAPACITY], types[UNIT_CAPACITY];
    uint8_t owners[UNIT_CAPACITY], alive[UNIT_CAPACITY];
    uint32_t selected[SELECTION_CAPACITY];
    uint32_t group_storage[GROUP_CAPACITY * STRONGHOLD_CONTROL_GROUP_COUNT];
} Fixture;

static void fixture_init(Fixture *f)
{
    const StrongholdWorldStorage storage = {
        .unit_ids = f->ids, .tile_x = f->x, .tile_y = f->y,
        .type_ids = f->types, .owners = f->owners, .alive = f->alive,
        .unit_capacity = UNIT_CAPACITY,
        .selection_ids = f->selected,
        .selection_capacity = SELECTION_CAPACITY,
        .control_group_ids = f->group_storage,
        .control_group_storage_count = GROUP_CAPACITY * STRONGHOLD_CONTROL_GROUP_COUNT,
        .control_group_unit_capacity = GROUP_CAPACITY
    };
    assert(stronghold_world_runtime_init(&f->world, &storage, 1u));
}

static void add_fixture_units(Fixture *f)
{
    assert(stronghold_world_add_unit(&f->world, 10u, 2u, 3u, 7u, 1u) == STRONGHOLD_WORLD_OK);
    assert(stronghold_world_add_unit(&f->world, 11u, 4u, 3u, 7u, 1u) == STRONGHOLD_WORLD_OK);
    assert(stronghold_world_add_unit(&f->world, 12u, 5u, 3u, 7u, 2u) == STRONGHOLD_WORLD_OK);
    assert(stronghold_world_add_unit(&f->world, 13u, 6u, 3u, 8u, 1u) == STRONGHOLD_WORLD_OK);
}

static StrongholdWorldInputFrame input_frame(StrongholdGamepadSample *sample, uint32_t now)
{
    StrongholdWorldInputFrame frame = {0};
    frame.sample = sample;
    frame.now_ms = now;
    frame.viewport_width = 1280u;
    frame.viewport_height = 720u;
    frame.cursor_speed_fp = 65536;
    frame.camera_speed_fp = 65536;
    frame.camera_max_x_fp = 100 * 65536;
    frame.camera_max_y_fp = 100 * 65536;
    return frame;
}

static void test_world_roster_selection_and_focus(void)
{
    Fixture f = {0};
    fixture_init(&f);
    add_fixture_units(&f);
    assert(stronghold_world_validate(&f.world));
    assert(stronghold_world_set_focus(&f.world, 10u) == STRONGHOLD_WORLD_OK);
    assert(stronghold_world_set_focus(&f.world, 12u) == STRONGHOLD_WORLD_NOT_OWNED);
    assert(stronghold_world_select_rectangle(&f.world, 1u, 2u, 4u, 4u));
    assert(f.world.selection.count == 2u);
    assert(f.selected[0] == 10u && f.selected[1] == 11u);

    StrongholdWorldUnitView view = {0};
    assert(stronghold_world_get_unit(&f.world, 11u, &view));
    assert(view.alive && view.tile_x == 4u && view.owner == 1u);
    assert(stronghold_world_set_unit_tile(&f.world, 11u, 9u, 9u) == STRONGHOLD_WORLD_OK);
    assert(stronghold_world_get_unit(&f.world, 11u, &view));
    assert(view.tile_x == 9u && view.tile_y == 9u);
}

static void test_input_router_uses_live_world_roster(void)
{
    Fixture f = {0};
    fixture_init(&f);
    add_fixture_units(&f);
    assert(stronghold_world_set_focus(&f.world, 10u) == STRONGHOLD_WORLD_OK);

    StrongholdGamepadSample sample = {0};
    StrongholdWorldInputFrame frame = input_frame(&sample, 100u);
    StrongholdRtsInputResult result = {0};

    sample.buttons = STRONGHOLD_PAD_A;
    assert(stronghold_world_input_update(&f.world, &frame, &result) == STRONGHOLD_WORLD_OK);
    sample.buttons = 0u;
    frame.now_ms = 140u;
    assert(stronghold_world_input_update(&f.world, &frame, &result) == STRONGHOLD_WORLD_OK);
    sample.buttons = STRONGHOLD_PAD_A;
    frame.now_ms = 220u;
    assert(stronghold_world_input_update(&f.world, &frame, &result) == STRONGHOLD_WORLD_OK);
    assert(result.selection_applied);
    assert(f.world.selection.count == 2u);
    assert(f.selected[0] == 10u && f.selected[1] == 11u);
}

static void test_remove_is_fail_closed_and_cleans_focus_selection(void)
{
    Fixture f = {0};
    fixture_init(&f);
    add_fixture_units(&f);
    assert(stronghold_world_set_focus(&f.world, 10u) == STRONGHOLD_WORLD_OK);
    assert(stronghold_world_select_rectangle(&f.world, 1u, 2u, 4u, 4u));
    assert(f.world.selection.count == 2u);

    assert(stronghold_world_remove_unit(&f.world, 10u) == STRONGHOLD_WORLD_OK);
    assert(!f.world.focused_unit_valid);
    assert(f.world.selection.count == 1u && f.selected[0] == 11u);
    assert(stronghold_world_set_focus(&f.world, 10u) == STRONGHOLD_WORLD_UNIT_NOT_FOUND);

    StrongholdWorldUnitView view = {0};
    assert(stronghold_world_get_unit(&f.world, 10u, &view));
    assert(!view.alive);
    assert(stronghold_world_validate(&f.world));
}

static void test_capacity_and_duplicate_guards(void)
{
    Fixture f = {0};
    fixture_init(&f);
    assert(stronghold_world_add_unit(&f.world, 1u, 0u, 0u, 1u, 1u) == STRONGHOLD_WORLD_OK);
    assert(stronghold_world_add_unit(&f.world, 1u, 1u, 1u, 1u, 1u) == STRONGHOLD_WORLD_DUPLICATE_UNIT);
    for (uint32_t id = 2u; id <= UNIT_CAPACITY; ++id)
        assert(stronghold_world_add_unit(&f.world, id, 0u, 0u, 1u, 1u) == STRONGHOLD_WORLD_OK);
    assert(stronghold_world_add_unit(&f.world, 99u, 0u, 0u, 1u, 1u) == STRONGHOLD_WORLD_CAPACITY_EXCEEDED);
}

int main(void)
{
    test_world_roster_selection_and_focus();
    test_input_router_uses_live_world_roster();
    test_remove_is_fail_closed_and_cleans_focus_selection();
    test_capacity_and_duplicate_guards();
    puts("PASS: bounded world roster, focus, selection and live controller routing");
    return 0;
}
