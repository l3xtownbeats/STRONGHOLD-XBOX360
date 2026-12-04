#include "unit_movement.h"

#include <limits.h>
#include <stddef.h>

static bool add_speed(uint32_t *speed, uint32_t increment)
{
    if (speed == NULL || *speed > UINT16_MAX - increment)
        return false;
    *speed += increment;
    return true;
}

bool stronghold_unit_movement_update_terrain(
    StrongholdUnitMovementState *state,
    uint8_t tile_height,
    const StrongholdUnitMovementContext *context)
{
    if (state == NULL || context == NULL)
        return false;

    StrongholdUnitMovementState next = *state;
    next.is_matching_speed = false;
    uint32_t calculated_speed = next.calculated_movement_speed;

    if ((context->logic_flags & STRONGHOLD_LOGIC_CLIMBABLE) != 0u) {
        calculated_speed = next.movement_speed;
    } else if (tile_height > next.terrain_or_climb_height) {
        const uint32_t difference =
            (uint32_t)tile_height - next.terrain_or_climb_height;
        if (difference > 16u) {
            next.terrain_or_climb_height = tile_height;
            calculated_speed = next.movement_speed;
        } else if (difference >= 12u) {
            next.terrain_or_climb_height =
                (uint8_t)(next.terrain_or_climb_height + 4u);
            calculated_speed = (uint32_t)next.movement_speed + 5u;
            next.movement_run_up_time = 12u;
        } else if (difference >= 8u) {
            next.terrain_or_climb_height =
                (uint8_t)(next.terrain_or_climb_height + 4u);
            calculated_speed = (uint32_t)next.movement_speed + 4u;
            next.movement_run_up_time = 8u;
        } else if (difference >= 4u) {
            next.terrain_or_climb_height =
                (uint8_t)(next.terrain_or_climb_height + 3u);
            calculated_speed = (uint32_t)next.movement_speed + 3u;
        } else if (difference >= 2u) {
            next.terrain_or_climb_height =
                (uint8_t)(next.terrain_or_climb_height + 2u);
            calculated_speed = (uint32_t)next.movement_speed + 1u;
        } else {
            next.terrain_or_climb_height =
                (uint8_t)(next.terrain_or_climb_height + 1u);
            calculated_speed = next.movement_speed;
        }
    } else if (tile_height < next.terrain_or_climb_height) {
        const uint32_t difference =
            (uint32_t)next.terrain_or_climb_height - tile_height;
        if (difference > 16u) {
            next.terrain_or_climb_height = tile_height;
            calculated_speed = next.movement_speed;
        } else if (difference >= 12u) {
            next.terrain_or_climb_height =
                (uint8_t)(next.terrain_or_climb_height - 4u);
            calculated_speed = next.movement_speed;
        } else if (difference >= 8u) {
            next.terrain_or_climb_height =
                (uint8_t)(next.terrain_or_climb_height - 3u);
            calculated_speed = next.movement_speed;
        } else if (difference >= 4u) {
            next.terrain_or_climb_height =
                (uint8_t)(next.terrain_or_climb_height - 2u);
            calculated_speed = next.movement_speed;
        } else {
            /*
             * OpenSHC's decompilation leaves calculatedMovementSpeed intact
             * for a downward height delta below four. Preserve that frame
             * carry-over instead of silently normalising it to base speed.
             */
            next.terrain_or_climb_height =
                (uint8_t)(next.terrain_or_climb_height - 1u);
        }
    } else if (!context->match_time_active) {
        calculated_speed = next.movement_speed;
    } else {
        calculated_speed = next.movement_speed;
        if (context->tribe_id_positive &&
            !context->tribe_has_unit_type &&
            !context->tribe_free_unit_speeds) {
            if (context->tribe_movement_speed > calculated_speed)
                calculated_speed = context->tribe_movement_speed;
            next.is_matching_speed = true;
        }
    }

    bool in_moat = (context->logic_flags & STRONGHOLD_LOGIC_MARSH) != 0u;
    if (in_moat && (context->macro_layer & 0x3Fu) == 1u)
        in_moat = false;
    if ((context->logic_flags & STRONGHOLD_LOGIC_MOAT) != 0u)
        in_moat = true;
    const bool in_ford =
        (context->logic_flags & STRONGHOLD_LOGIC_FORD) != 0u;

    int16_t negative_height = next.negative_height;
    if (in_moat) {
        if (negative_height < 24)
            negative_height += 4;
        if (negative_height < 5) {
            if (!add_speed(&calculated_speed, 3u))
                return false;
        } else if (negative_height < 10) {
            if (!add_speed(&calculated_speed, 4u))
                return false;
        } else if (!add_speed(&calculated_speed, 6u)) {
            return false;
        }
    } else if (in_ford) {
        if (negative_height < 16)
            negative_height += 4;
        if (!add_speed(&calculated_speed, 2u))
            return false;
    } else if (negative_height != 0) {
        negative_height -= 8;
        if (negative_height < 0)
            negative_height = 0;
        if (!add_speed(&calculated_speed, 3u))
            return false;
    }

    if (negative_height < INT8_MIN || negative_height > INT8_MAX ||
        calculated_speed > UINT16_MAX)
        return false;
    next.negative_height = (int8_t)negative_height;
    next.calculated_movement_speed = (uint16_t)calculated_speed;
    *state = next;
    return true;
}
