#ifndef STRONGHOLD_WORLD_RUNTIME_H
#define STRONGHOLD_WORLD_RUNTIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rts_input_router.h"

typedef struct {
    uint32_t *unit_ids;
    uint16_t *tile_x;
    uint16_t *tile_y;
    uint16_t *type_ids;
    uint8_t *owners;
    uint8_t *alive;
    size_t unit_capacity;
    uint32_t *selection_ids;
    size_t selection_capacity;
    uint32_t *control_group_ids;
    size_t control_group_storage_count;
    size_t control_group_unit_capacity;
} StrongholdWorldStorage;

typedef struct {
    uint32_t id;
    uint16_t tile_x;
    uint16_t tile_y;
    uint16_t type_id;
    uint8_t owner;
    bool alive;
} StrongholdWorldUnitView;

typedef enum {
    STRONGHOLD_WORLD_OK = 0,
    STRONGHOLD_WORLD_INVALID_ARGUMENT,
    STRONGHOLD_WORLD_INVALID_STATE,
    STRONGHOLD_WORLD_CAPACITY_EXCEEDED,
    STRONGHOLD_WORLD_DUPLICATE_UNIT,
    STRONGHOLD_WORLD_UNIT_NOT_FOUND,
    STRONGHOLD_WORLD_NOT_OWNED,
    STRONGHOLD_WORLD_INPUT_FAILURE
} StrongholdWorldStatus;

/*
 * Bounded, caller-owned runtime composition for the unit roster, selection,
 * control groups and normalized controller input. This is not a map decoder,
 * simulation tick, building system, or complete game-world implementation.
 */
typedef struct {
    StrongholdWorldStorage storage;
    size_t unit_count;
    uint8_t local_owner;
    uint32_t focused_unit_id;
    bool focused_unit_valid;
    bool initialized;
    StrongholdUnitSelection selection;
    StrongholdControlGroups groups;
    StrongholdRtsInputRouter input;
} StrongholdWorldRuntime;

typedef struct {
    const StrongholdGamepadSample *sample;
    uint32_t now_ms;
    uint32_t viewport_width;
    uint32_t viewport_height;
    int32_t cursor_speed_fp;
    int32_t camera_speed_fp;
    int32_t camera_max_x_fp;
    int32_t camera_max_y_fp;
} StrongholdWorldInputFrame;

bool stronghold_world_runtime_init(
    StrongholdWorldRuntime *world,
    const StrongholdWorldStorage *storage,
    uint8_t local_owner);

StrongholdWorldStatus stronghold_world_add_unit(
    StrongholdWorldRuntime *world,
    uint32_t id,
    uint16_t tile_x,
    uint16_t tile_y,
    uint16_t type_id,
    uint8_t owner);

StrongholdWorldStatus stronghold_world_remove_unit(
    StrongholdWorldRuntime *world,
    uint32_t id);

StrongholdWorldStatus stronghold_world_set_unit_tile(
    StrongholdWorldRuntime *world,
    uint32_t id,
    uint16_t tile_x,
    uint16_t tile_y);

StrongholdWorldStatus stronghold_world_set_focus(
    StrongholdWorldRuntime *world,
    uint32_t id);

void stronghold_world_clear_focus(StrongholdWorldRuntime *world);
void stronghold_world_clear_selection(StrongholdWorldRuntime *world);

bool stronghold_world_select_rectangle(
    StrongholdWorldRuntime *world,
    uint16_t x0,
    uint16_t y0,
    uint16_t x1,
    uint16_t y1);

StrongholdWorldStatus stronghold_world_input_update(
    StrongholdWorldRuntime *world,
    const StrongholdWorldInputFrame *frame,
    StrongholdRtsInputResult *result);

bool stronghold_world_get_unit(
    const StrongholdWorldRuntime *world,
    uint32_t id,
    StrongholdWorldUnitView *view);

bool stronghold_world_validate(const StrongholdWorldRuntime *world);

#endif
