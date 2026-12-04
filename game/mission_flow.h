#ifndef STRONGHOLD_MISSION_FLOW_H
#define STRONGHOLD_MISSION_FLOW_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    STRONGHOLD_MISSION_MENU = 0,
    STRONGHOLD_MISSION_RUNNING,
    STRONGHOLD_MISSION_PAUSED,
    STRONGHOLD_MISSION_VICTORY,
    STRONGHOLD_MISSION_DEFEAT
} StrongholdMissionPhase;

typedef enum {
    STRONGHOLD_MISSION_OK = 0,
    STRONGHOLD_MISSION_INVALID_ARGUMENT,
    STRONGHOLD_MISSION_INVALID_STATE,
    STRONGHOLD_MISSION_TICK_OVERFLOW
} StrongholdMissionStatus;

/*
 * Platform-independent mission flow controller.
 *
 * It owns only the mission lifecycle and deterministic simulation tick count.
 * It deliberately does not invent campaign rules: the game/simulation layer
 * decides when the configured victory or defeat conditions have been met and
 * reports that outcome here.
 */
typedef struct {
    uint32_t mission_id;
    uint64_t elapsed_ticks;
    StrongholdMissionPhase phase;
} StrongholdMissionFlow;

void stronghold_mission_flow_init(StrongholdMissionFlow *flow);
bool stronghold_mission_flow_validate(const StrongholdMissionFlow *flow);
StrongholdMissionStatus stronghold_mission_flow_start(
    StrongholdMissionFlow *flow, uint32_t mission_id);
StrongholdMissionStatus stronghold_mission_flow_pause(
    StrongholdMissionFlow *flow);
StrongholdMissionStatus stronghold_mission_flow_resume(
    StrongholdMissionFlow *flow);
StrongholdMissionStatus stronghold_mission_flow_advance(
    StrongholdMissionFlow *flow, uint64_t ticks);
StrongholdMissionStatus stronghold_mission_flow_finish(
    StrongholdMissionFlow *flow, StrongholdMissionPhase outcome);
StrongholdMissionStatus stronghold_mission_flow_return_to_menu(
    StrongholdMissionFlow *flow);

#endif
