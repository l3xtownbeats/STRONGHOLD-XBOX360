#ifndef STRONGHOLD_UNIT_SELECTION_H
#define STRONGHOLD_UNIT_SELECTION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "control_groups.h"

enum { STRONGHOLD_UNIT_ROSTER_MAX_UNITS = 4096 };

typedef struct {
    const uint32_t *ids;
    const uint16_t *tile_x;
    const uint16_t *tile_y;
    const uint16_t *type_ids;
    const uint8_t *owners;
    const uint8_t *alive;
    size_t count;
} StrongholdUnitRoster;

typedef struct {
    uint32_t *ids;
    size_t capacity;
    size_t count;
} StrongholdUnitSelection;

/* All operations are allocation-free and preserve roster/group ordering. */
bool stronghold_unit_selection_rectangle(
    StrongholdUnitSelection *selection,
    const StrongholdUnitRoster *roster,
    uint8_t owner,
    uint16_t x0,
    uint16_t y0,
    uint16_t x1,
    uint16_t y1);

bool stronghold_unit_selection_type(
    StrongholdUnitSelection *selection,
    const StrongholdUnitRoster *roster,
    uint8_t owner,
    uint32_t focused_unit_id);

bool stronghold_unit_selection_assign_group(
    const StrongholdUnitSelection *selection,
    StrongholdControlGroups *groups,
    uint8_t slot);

bool stronghold_unit_selection_select_group(
    StrongholdUnitSelection *selection,
    const StrongholdControlGroups *groups,
    const StrongholdUnitRoster *roster,
    uint8_t slot,
    uint8_t owner);

void stronghold_unit_selection_clear(StrongholdUnitSelection *selection);
bool stronghold_unit_selection_contains(
    const StrongholdUnitSelection *selection,
    uint32_t unit_id);

#endif
