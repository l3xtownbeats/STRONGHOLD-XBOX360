#include "mission_flow.h"

#include <stddef.h>
#include <string.h>

void stronghold_mission_flow_init(StrongholdMissionFlow *flow)
{
    if (flow == NULL)
        return;
    memset(flow, 0, sizeof(*flow));
    flow->phase = STRONGHOLD_MISSION_MENU;
}

bool stronghold_mission_flow_validate(const StrongholdMissionFlow *flow)
{
    if (flow == NULL)
        return false;
    switch (flow->phase) {
    case STRONGHOLD_MISSION_MENU:
        return flow->mission_id == 0u && flow->elapsed_ticks == 0u;
    case STRONGHOLD_MISSION_RUNNING:
    case STRONGHOLD_MISSION_PAUSED:
    case STRONGHOLD_MISSION_VICTORY:
    case STRONGHOLD_MISSION_DEFEAT:
        return flow->mission_id != 0u;
    default:
        return false;
    }
}

StrongholdMissionStatus stronghold_mission_flow_start(
    StrongholdMissionFlow *flow, uint32_t mission_id)
{
    if (flow == NULL || mission_id == 0u)
        return STRONGHOLD_MISSION_INVALID_ARGUMENT;
    if (!stronghold_mission_flow_validate(flow) ||
        flow->phase != STRONGHOLD_MISSION_MENU)
        return STRONGHOLD_MISSION_INVALID_STATE;

    flow->mission_id = mission_id;
    flow->elapsed_ticks = 0u;
    flow->phase = STRONGHOLD_MISSION_RUNNING;
    return STRONGHOLD_MISSION_OK;
}

StrongholdMissionStatus stronghold_mission_flow_pause(
    StrongholdMissionFlow *flow)
{
    if (!stronghold_mission_flow_validate(flow) ||
        flow->phase != STRONGHOLD_MISSION_RUNNING)
        return STRONGHOLD_MISSION_INVALID_STATE;
    flow->phase = STRONGHOLD_MISSION_PAUSED;
    return STRONGHOLD_MISSION_OK;
}

StrongholdMissionStatus stronghold_mission_flow_resume(
    StrongholdMissionFlow *flow)
{
    if (!stronghold_mission_flow_validate(flow) ||
        flow->phase != STRONGHOLD_MISSION_PAUSED)
        return STRONGHOLD_MISSION_INVALID_STATE;
    flow->phase = STRONGHOLD_MISSION_RUNNING;
    return STRONGHOLD_MISSION_OK;
}

StrongholdMissionStatus stronghold_mission_flow_advance(
    StrongholdMissionFlow *flow, uint64_t ticks)
{
    if (!stronghold_mission_flow_validate(flow) ||
        flow->phase != STRONGHOLD_MISSION_RUNNING)
        return STRONGHOLD_MISSION_INVALID_STATE;
    if (ticks > UINT64_MAX - flow->elapsed_ticks)
        return STRONGHOLD_MISSION_TICK_OVERFLOW;
    flow->elapsed_ticks += ticks;
    return STRONGHOLD_MISSION_OK;
}

StrongholdMissionStatus stronghold_mission_flow_finish(
    StrongholdMissionFlow *flow, StrongholdMissionPhase outcome)
{
    if (!stronghold_mission_flow_validate(flow) ||
        flow->phase != STRONGHOLD_MISSION_RUNNING)
        return STRONGHOLD_MISSION_INVALID_STATE;
    if (outcome != STRONGHOLD_MISSION_VICTORY &&
        outcome != STRONGHOLD_MISSION_DEFEAT)
        return STRONGHOLD_MISSION_INVALID_ARGUMENT;
    flow->phase = outcome;
    return STRONGHOLD_MISSION_OK;
}

StrongholdMissionStatus stronghold_mission_flow_return_to_menu(
    StrongholdMissionFlow *flow)
{
    if (!stronghold_mission_flow_validate(flow) ||
        (flow->phase != STRONGHOLD_MISSION_VICTORY &&
         flow->phase != STRONGHOLD_MISSION_DEFEAT))
        return STRONGHOLD_MISSION_INVALID_STATE;
    stronghold_mission_flow_init(flow);
    return STRONGHOLD_MISSION_OK;
}
