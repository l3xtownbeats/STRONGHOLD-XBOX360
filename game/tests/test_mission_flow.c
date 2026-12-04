#include "mission_flow.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static void test_start_pause_resume_and_tick_accounting(void)
{
    StrongholdMissionFlow flow;
    stronghold_mission_flow_init(&flow);
    assert(stronghold_mission_flow_validate(&flow));
    assert(flow.phase == STRONGHOLD_MISSION_MENU);
    assert(stronghold_mission_flow_start(&flow, 0u) ==
           STRONGHOLD_MISSION_INVALID_ARGUMENT);
    assert(stronghold_mission_flow_start(&flow, 1u) == STRONGHOLD_MISSION_OK);
    assert(stronghold_mission_flow_start(&flow, 2u) ==
           STRONGHOLD_MISSION_INVALID_STATE);
    assert(stronghold_mission_flow_advance(&flow, 120u) ==
           STRONGHOLD_MISSION_OK);
    assert(flow.elapsed_ticks == 120u);
    assert(stronghold_mission_flow_pause(&flow) == STRONGHOLD_MISSION_OK);
    assert(stronghold_mission_flow_advance(&flow, 1u) ==
           STRONGHOLD_MISSION_INVALID_STATE);
    assert(flow.elapsed_ticks == 120u);
    assert(stronghold_mission_flow_resume(&flow) == STRONGHOLD_MISSION_OK);
    assert(stronghold_mission_flow_advance(&flow, 30u) ==
           STRONGHOLD_MISSION_OK);
    assert(flow.elapsed_ticks == 150u);
    assert(stronghold_mission_flow_validate(&flow));
}

static void test_terminal_outcomes_and_reset(void)
{
    StrongholdMissionFlow flow;
    stronghold_mission_flow_init(&flow);
    assert(stronghold_mission_flow_start(&flow, 7u) == STRONGHOLD_MISSION_OK);
    assert(stronghold_mission_flow_finish(
        &flow, STRONGHOLD_MISSION_PAUSED) ==
        STRONGHOLD_MISSION_INVALID_ARGUMENT);
    assert(stronghold_mission_flow_finish(
        &flow, STRONGHOLD_MISSION_VICTORY) == STRONGHOLD_MISSION_OK);
    assert(stronghold_mission_flow_advance(&flow, 1u) ==
           STRONGHOLD_MISSION_INVALID_STATE);
    assert(stronghold_mission_flow_finish(
        &flow, STRONGHOLD_MISSION_DEFEAT) ==
        STRONGHOLD_MISSION_INVALID_STATE);
    assert(stronghold_mission_flow_return_to_menu(&flow) ==
           STRONGHOLD_MISSION_OK);
    assert(flow.phase == STRONGHOLD_MISSION_MENU);
    assert(flow.mission_id == 0u && flow.elapsed_ticks == 0u);

    assert(stronghold_mission_flow_start(&flow, 8u) == STRONGHOLD_MISSION_OK);
    assert(stronghold_mission_flow_finish(
        &flow, STRONGHOLD_MISSION_DEFEAT) == STRONGHOLD_MISSION_OK);
    assert(stronghold_mission_flow_return_to_menu(&flow) ==
           STRONGHOLD_MISSION_OK);
    assert(stronghold_mission_flow_validate(&flow));
}

static void test_overflow_is_transactional(void)
{
    StrongholdMissionFlow flow;
    stronghold_mission_flow_init(&flow);
    assert(stronghold_mission_flow_start(&flow, 1u) == STRONGHOLD_MISSION_OK);
    flow.elapsed_ticks = UINT64_MAX - 2u;
    assert(stronghold_mission_flow_advance(&flow, 3u) ==
           STRONGHOLD_MISSION_TICK_OVERFLOW);
    assert(flow.elapsed_ticks == UINT64_MAX - 2u);
    assert(stronghold_mission_flow_advance(&flow, 2u) ==
           STRONGHOLD_MISSION_OK);
    assert(flow.elapsed_ticks == UINT64_MAX);
}

int main(void)
{
    test_start_pause_resume_and_tick_accounting();
    test_terminal_outcomes_and_reset();
    test_overflow_is_transactional();
    puts("PASS: portable mission lifecycle, pause, outcomes and fixed-tick accounting");
    return 0;
}
