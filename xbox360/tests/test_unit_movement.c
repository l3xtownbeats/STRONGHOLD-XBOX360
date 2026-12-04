#include "unit_movement.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static StrongholdUnitMovementState state_make(
    uint16_t base, uint16_t current, uint8_t terrain)
{
    StrongholdUnitMovementState state = {
        .movement_speed = base,
        .calculated_movement_speed = current,
        .terrain_or_climb_height = terrain
    };
    return state;
}

static StrongholdUnitMovementContext context_make(uint32_t flags)
{
    StrongholdUnitMovementContext context = { .logic_flags = flags };
    return context;
}

static void test_uphill_thresholds(void)
{
    StrongholdUnitMovementState state = state_make(20u, 3u, 10u);
    StrongholdUnitMovementContext context = context_make(0u);
    assert(stronghold_unit_movement_update_terrain(&state, 24u, &context));
    assert(state.terrain_or_climb_height == 14u);
    assert(state.calculated_movement_speed == 25u);
    assert(state.movement_run_up_time == 12u);

    state = state_make(20u, 3u, 10u);
    assert(stronghold_unit_movement_update_terrain(&state, 19u, &context));
    assert(state.terrain_or_climb_height == 14u);
    assert(state.calculated_movement_speed == 24u);
    assert(state.movement_run_up_time == 8u);

    state = state_make(20u, 3u, 10u);
    assert(stronghold_unit_movement_update_terrain(&state, 15u, &context));
    assert(state.terrain_or_climb_height == 13u);
    assert(state.calculated_movement_speed == 23u);

    state = state_make(20u, 3u, 10u);
    assert(stronghold_unit_movement_update_terrain(&state, 13u, &context));
    assert(state.terrain_or_climb_height == 12u);
    assert(state.calculated_movement_speed == 21u);

    state = state_make(20u, 3u, 10u);
    assert(stronghold_unit_movement_update_terrain(&state, 11u, &context));
    assert(state.terrain_or_climb_height == 11u);
    assert(state.calculated_movement_speed == 20u);

    state = state_make(20u, 3u, 10u);
    assert(stronghold_unit_movement_update_terrain(&state, 27u, &context));
    assert(state.terrain_or_climb_height == 27u);
    assert(state.calculated_movement_speed == 20u);
}

static void test_downhill_thresholds_and_frame_carry(void)
{
    StrongholdUnitMovementContext context = context_make(0u);
    StrongholdUnitMovementState state = state_make(20u, 4u, 20u);
    assert(stronghold_unit_movement_update_terrain(&state, 6u, &context));
    assert(state.terrain_or_climb_height == 16u);
    assert(state.calculated_movement_speed == 20u);

    state = state_make(20u, 4u, 19u);
    assert(stronghold_unit_movement_update_terrain(&state, 10u, &context));
    assert(state.terrain_or_climb_height == 16u);
    assert(state.calculated_movement_speed == 20u);

    state = state_make(20u, 4u, 15u);
    assert(stronghold_unit_movement_update_terrain(&state, 10u, &context));
    assert(state.terrain_or_climb_height == 13u);
    assert(state.calculated_movement_speed == 20u);

    state = state_make(20u, 77u, 13u);
    assert(stronghold_unit_movement_update_terrain(&state, 10u, &context));
    assert(state.terrain_or_climb_height == 12u);
    assert(state.calculated_movement_speed == 77u);

    state = state_make(20u, 4u, 30u);
    assert(stronghold_unit_movement_update_terrain(&state, 10u, &context));
    assert(state.terrain_or_climb_height == 10u);
    assert(state.calculated_movement_speed == 20u);
}

static void test_road_moat_ford_and_recovery(void)
{
    StrongholdUnitMovementState state = state_make(20u, 1u, 10u);
    StrongholdUnitMovementContext context =
        context_make(STRONGHOLD_LOGIC_CLIMBABLE);
    assert(stronghold_unit_movement_update_terrain(&state, 40u, &context));
    assert(state.terrain_or_climb_height == 10u);
    assert(state.calculated_movement_speed == 20u);

    state = state_make(20u, 1u, 10u);
    context = context_make(STRONGHOLD_LOGIC_MARSH);
    context.macro_layer = 1u;
    assert(stronghold_unit_movement_update_terrain(&state, 10u, &context));
    assert(state.negative_height == 0);
    assert(state.calculated_movement_speed == 20u);

    state = state_make(20u, 1u, 10u);
    context.logic_flags |= STRONGHOLD_LOGIC_MOAT;
    assert(stronghold_unit_movement_update_terrain(&state, 10u, &context));
    assert(state.negative_height == 4);
    assert(state.calculated_movement_speed == 23u);

    state = state_make(20u, 1u, 10u);
    context = context_make(STRONGHOLD_LOGIC_MARSH);
    state.negative_height = 8;
    assert(stronghold_unit_movement_update_terrain(&state, 10u, &context));
    assert(state.negative_height == 12);
    assert(state.calculated_movement_speed == 26u);

    state = state_make(20u, 1u, 10u);
    context = context_make(STRONGHOLD_LOGIC_FORD);
    assert(stronghold_unit_movement_update_terrain(&state, 10u, &context));
    assert(state.negative_height == 4);
    assert(state.calculated_movement_speed == 22u);

    state = state_make(20u, 1u, 10u);
    state.negative_height = 10;
    context = context_make(0u);
    assert(stronghold_unit_movement_update_terrain(&state, 10u, &context));
    assert(state.negative_height == 2);
    assert(state.calculated_movement_speed == 23u);
}

static void test_tribe_speed_and_atomic_failure(void)
{
    StrongholdUnitMovementState state = state_make(20u, 0u, 10u);
    StrongholdUnitMovementContext context = context_make(0u);
    context.match_time_active = true;
    context.tribe_id_positive = true;
    context.tribe_movement_speed = 28u;
    assert(stronghold_unit_movement_update_terrain(&state, 10u, &context));
    assert(state.calculated_movement_speed == 28u);
    assert(state.is_matching_speed);

    context.tribe_movement_speed = 12u;
    assert(stronghold_unit_movement_update_terrain(&state, 10u, &context));
    assert(state.calculated_movement_speed == 20u);

    state = state_make(UINT16_MAX, 7u, 10u);
    context = context_make(STRONGHOLD_LOGIC_MOAT);
    const StrongholdUnitMovementState before = state;
    assert(!stronghold_unit_movement_update_terrain(&state, 10u, &context));
    assert(state.movement_speed == before.movement_speed);
    assert(state.calculated_movement_speed == before.calculated_movement_speed);
    assert(state.terrain_or_climb_height == before.terrain_or_climb_height);
    assert(state.negative_height == before.negative_height);
    assert(state.movement_run_up_time == before.movement_run_up_time);
    assert(state.is_matching_speed == before.is_matching_speed);

    assert(!stronghold_unit_movement_update_terrain(NULL, 10u, &context));
    assert(!stronghold_unit_movement_update_terrain(&state, 10u, NULL));
}

int main(void)
{
    test_uphill_thresholds();
    test_downhill_thresholds_and_frame_carry();
    test_road_moat_ford_and_recovery();
    test_tribe_speed_and_atomic_failure();
    puts("PASS: OpenSHC-derived unit terrain, climb, moat, ford and tribe speed rules");
    return 0;
}
