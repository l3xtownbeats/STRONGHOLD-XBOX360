#ifndef STRONGHOLD_UNIT_MOVEMENT_H
#define STRONGHOLD_UNIT_MOVEMENT_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Logic-layer bits verified against OpenSHC (GPL-3.0), Logic1.hpp.
 * These are Crusader-derived fallback semantics until original Stronghold
 * 2001 unit movement data is source-locked under R93.
 */
enum {
    STRONGHOLD_LOGIC_FORD      = 0x00200000u,
    STRONGHOLD_LOGIC_CLIMBABLE = 0x00800000u,
    STRONGHOLD_LOGIC_MARSH     = 0x20000000u,
    STRONGHOLD_LOGIC_MOAT      = 0x40000000u
};

typedef struct {
    uint16_t movement_speed;
    uint16_t calculated_movement_speed;
    uint8_t terrain_or_climb_height;
    int8_t negative_height;
    uint8_t movement_run_up_time;
    bool is_matching_speed;
} StrongholdUnitMovementState;

typedef struct {
    uint32_t logic_flags;
    uint8_t macro_layer;
    bool match_time_active;
    bool tribe_id_positive;
    bool tribe_has_unit_type;
    bool tribe_free_unit_speeds;
    uint16_t tribe_movement_speed;
} StrongholdUnitMovementContext;

/*
 * Port of the terrain/climb/moat/ford speed branch from:
 * sourcehold/OpenSHC@40cbb1cb78a5d1631d2d971ae26f32fe813688e
 * src/OpenSHC/Map/Units/UnitsState/calculateUnitMovementSpeed.cpp
 *
 * The update is transactional: overflow or invalid arguments leave state
 * unchanged. Side effects for tree spotting, combat accounting and cadence
 * throttling remain in their owning systems.
 */
bool stronghold_unit_movement_update_terrain(
    StrongholdUnitMovementState *state,
    uint8_t tile_height,
    const StrongholdUnitMovementContext *context);

#endif
