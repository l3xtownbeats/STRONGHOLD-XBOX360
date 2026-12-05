#include "world_runtime.h"

#include <string.h>

static bool storage_valid(const StrongholdWorldStorage *storage)
{
    if (storage == NULL ||
        storage->unit_capacity == 0u ||
        storage->unit_capacity > STRONGHOLD_UNIT_ROSTER_MAX_UNITS ||
        storage->selection_capacity > storage->unit_capacity ||
        storage->selection_capacity == 0u ||
        storage->unit_ids == NULL || storage->tile_x == NULL ||
        storage->tile_y == NULL || storage->type_ids == NULL ||
        storage->owners == NULL || storage->alive == NULL ||
        storage->selection_ids == NULL ||
        storage->control_group_ids == NULL ||
        storage->control_group_unit_capacity == 0u ||
        storage->control_group_unit_capacity > STRONGHOLD_CONTROL_GROUP_MAX_UNITS ||
        storage->control_group_unit_capacity > SIZE_MAX / STRONGHOLD_CONTROL_GROUP_COUNT)
        return false;

    return storage->control_group_storage_count >=
        storage->control_group_unit_capacity * STRONGHOLD_CONTROL_GROUP_COUNT;
}

static size_t find_unit_index(const StrongholdWorldRuntime *world, uint32_t id)
{
    for (size_t i = 0u; i < world->unit_count; ++i) {
        if (world->storage.unit_ids[i] == id)
            return i;
    }
    return world->unit_count;
}

static StrongholdUnitRoster roster_view(const StrongholdWorldRuntime *world)
{
    StrongholdUnitRoster roster = {
        world->storage.unit_ids,
        world->storage.tile_x,
        world->storage.tile_y,
        world->storage.type_ids,
        world->storage.owners,
        world->storage.alive,
        world->unit_count
    };
    return roster;
}

bool stronghold_world_runtime_init(
    StrongholdWorldRuntime *world,
    const StrongholdWorldStorage *storage,
    uint8_t local_owner)
{
    if (world == NULL)
        return false;
    *world = (StrongholdWorldRuntime){0};
    if (!storage_valid(storage))
        return false;

    world->storage = *storage;
    world->local_owner = local_owner;
    world->selection = (StrongholdUnitSelection){
        storage->selection_ids, storage->selection_capacity, 0u
    };
    if (!stronghold_control_groups_init(
            &world->groups,
            storage->control_group_ids,
            storage->control_group_storage_count,
            storage->control_group_unit_capacity)) {
        *world = (StrongholdWorldRuntime){0};
        return false;
    }

    memset(storage->alive, 0, storage->unit_capacity * sizeof(*storage->alive));
    memset(storage->selection_ids, 0,
           storage->selection_capacity * sizeof(*storage->selection_ids));
    stronghold_rts_input_reset(&world->input);
    world->initialized = true;
    return true;
}

bool stronghold_world_validate(const StrongholdWorldRuntime *world)
{
    if (world == NULL || !world->initialized ||
        !storage_valid(&world->storage) ||
        world->unit_count > world->storage.unit_capacity ||
        world->selection.count > world->selection.capacity ||
        world->selection.capacity != world->storage.selection_capacity ||
        world->selection.ids != world->storage.selection_ids ||
        world->groups.storage != world->storage.control_group_ids ||
        world->groups.unit_capacity != world->storage.control_group_unit_capacity)
        return false;

    for (size_t i = 0u; i < world->unit_count; ++i) {
        for (size_t j = 0u; j < i; ++j) {
            if (world->storage.unit_ids[i] == world->storage.unit_ids[j])
                return false;
        }
    }

    if (world->focused_unit_valid) {
        const size_t focused = find_unit_index(world, world->focused_unit_id);
        if (focused == world->unit_count ||
            world->storage.alive[focused] == 0u ||
            world->storage.owners[focused] != world->local_owner)
            return false;
    }
    return true;
}

StrongholdWorldStatus stronghold_world_add_unit(
    StrongholdWorldRuntime *world,
    uint32_t id,
    uint16_t tile_x,
    uint16_t tile_y,
    uint16_t type_id,
    uint8_t owner)
{
    if (!stronghold_world_validate(world))
        return STRONGHOLD_WORLD_INVALID_STATE;
    if (find_unit_index(world, id) != world->unit_count)
        return STRONGHOLD_WORLD_DUPLICATE_UNIT;
    if (world->unit_count >= world->storage.unit_capacity)
        return STRONGHOLD_WORLD_CAPACITY_EXCEEDED;

    const size_t slot = world->unit_count;
    world->storage.unit_ids[slot] = id;
    world->storage.tile_x[slot] = tile_x;
    world->storage.tile_y[slot] = tile_y;
    world->storage.type_ids[slot] = type_id;
    world->storage.owners[slot] = owner;
    world->storage.alive[slot] = 1u;
    ++world->unit_count;
    return STRONGHOLD_WORLD_OK;
}

StrongholdWorldStatus stronghold_world_remove_unit(
    StrongholdWorldRuntime *world,
    uint32_t id)
{
    if (!stronghold_world_validate(world))
        return STRONGHOLD_WORLD_INVALID_STATE;
    const size_t index = find_unit_index(world, id);
    if (index == world->unit_count)
        return STRONGHOLD_WORLD_UNIT_NOT_FOUND;

    world->storage.alive[index] = 0u;
    if (world->focused_unit_valid && world->focused_unit_id == id)
        stronghold_world_clear_focus(world);

    size_t out = 0u;
    for (size_t i = 0u; i < world->selection.count; ++i) {
        if (world->selection.ids[i] != id)
            world->selection.ids[out++] = world->selection.ids[i];
    }
    world->selection.count = out;
    return STRONGHOLD_WORLD_OK;
}

StrongholdWorldStatus stronghold_world_set_unit_tile(
    StrongholdWorldRuntime *world,
    uint32_t id,
    uint16_t tile_x,
    uint16_t tile_y)
{
    if (!stronghold_world_validate(world))
        return STRONGHOLD_WORLD_INVALID_STATE;
    const size_t index = find_unit_index(world, id);
    if (index == world->unit_count || world->storage.alive[index] == 0u)
        return STRONGHOLD_WORLD_UNIT_NOT_FOUND;

    world->storage.tile_x[index] = tile_x;
    world->storage.tile_y[index] = tile_y;
    return STRONGHOLD_WORLD_OK;
}

StrongholdWorldStatus stronghold_world_set_focus(
    StrongholdWorldRuntime *world,
    uint32_t id)
{
    if (!stronghold_world_validate(world))
        return STRONGHOLD_WORLD_INVALID_STATE;
    const size_t index = find_unit_index(world, id);
    if (index == world->unit_count || world->storage.alive[index] == 0u)
        return STRONGHOLD_WORLD_UNIT_NOT_FOUND;
    if (world->storage.owners[index] != world->local_owner)
        return STRONGHOLD_WORLD_NOT_OWNED;

    world->focused_unit_id = id;
    world->focused_unit_valid = true;
    return STRONGHOLD_WORLD_OK;
}

void stronghold_world_clear_focus(StrongholdWorldRuntime *world)
{
    if (world == NULL)
        return;
    world->focused_unit_id = 0u;
    world->focused_unit_valid = false;
}

void stronghold_world_clear_selection(StrongholdWorldRuntime *world)
{
    if (world == NULL)
        return;
    stronghold_unit_selection_clear(&world->selection);
}

bool stronghold_world_select_rectangle(
    StrongholdWorldRuntime *world,
    uint16_t x0,
    uint16_t y0,
    uint16_t x1,
    uint16_t y1)
{
    if (!stronghold_world_validate(world))
        return false;
    const StrongholdUnitRoster roster = roster_view(world);
    return stronghold_unit_selection_rectangle(
        &world->selection, &roster, world->local_owner, x0, y0, x1, y1);
}

StrongholdWorldStatus stronghold_world_input_update(
    StrongholdWorldRuntime *world,
    const StrongholdWorldInputFrame *frame,
    StrongholdRtsInputResult *result)
{
    if (result != NULL)
        *result = (StrongholdRtsInputResult){0};
    if (!stronghold_world_validate(world) || frame == NULL ||
        frame->sample == NULL || result == NULL)
        return STRONGHOLD_WORLD_INVALID_ARGUMENT;

    const StrongholdUnitRoster roster = roster_view(world);
    const StrongholdRtsInputFrame input_frame = {
        .sample = frame->sample,
        .roster = &roster,
        .selection = &world->selection,
        .groups = &world->groups,
        .now_ms = frame->now_ms,
        .viewport_width = frame->viewport_width,
        .viewport_height = frame->viewport_height,
        .cursor_speed_fp = frame->cursor_speed_fp,
        .camera_speed_fp = frame->camera_speed_fp,
        .camera_max_x_fp = frame->camera_max_x_fp,
        .camera_max_y_fp = frame->camera_max_y_fp,
        .owner = world->local_owner,
        .focused_unit_id = world->focused_unit_id,
        .focused_unit_valid = world->focused_unit_valid
    };
    const StrongholdRtsInputStatus status = stronghold_rts_input_update(
        &world->input, &input_frame, result);
    return status == STRONGHOLD_RTS_INPUT_OK
        ? STRONGHOLD_WORLD_OK
        : STRONGHOLD_WORLD_INPUT_FAILURE;
}

bool stronghold_world_get_unit(
    const StrongholdWorldRuntime *world,
    uint32_t id,
    StrongholdWorldUnitView *view)
{
    if (!stronghold_world_validate(world) || view == NULL)
        return false;
    const size_t index = find_unit_index(world, id);
    if (index == world->unit_count)
        return false;

    *view = (StrongholdWorldUnitView){
        .id = world->storage.unit_ids[index],
        .tile_x = world->storage.tile_x[index],
        .tile_y = world->storage.tile_y[index],
        .type_id = world->storage.type_ids[index],
        .owner = world->storage.owners[index],
        .alive = world->storage.alive[index] != 0u
    };
    return true;
}
