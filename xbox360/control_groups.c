#include "control_groups.h"

#include <string.h>

static bool control_groups_valid(const StrongholdControlGroups *groups)
{
    return groups != NULL &&
        groups->storage != NULL &&
        groups->unit_capacity != 0u &&
        groups->unit_capacity <= STRONGHOLD_CONTROL_GROUP_MAX_UNITS &&
        groups->unit_capacity <= SIZE_MAX / STRONGHOLD_CONTROL_GROUP_COUNT &&
        groups->storage_count >=
            groups->unit_capacity * STRONGHOLD_CONTROL_GROUP_COUNT;
}

bool stronghold_control_groups_init(
    StrongholdControlGroups *groups,
    uint32_t *storage,
    size_t storage_count,
    size_t unit_capacity)
{
    if (groups == NULL)
        return false;

    *groups = (StrongholdControlGroups){0};
    if (storage == NULL || unit_capacity == 0u ||
        unit_capacity > STRONGHOLD_CONTROL_GROUP_MAX_UNITS ||
        unit_capacity > SIZE_MAX / STRONGHOLD_CONTROL_GROUP_COUNT ||
        storage_count < unit_capacity * STRONGHOLD_CONTROL_GROUP_COUNT)
        return false;

    groups->storage = storage;
    groups->unit_capacity = unit_capacity;
    groups->storage_count = storage_count;
    memset(storage, 0,
           unit_capacity * STRONGHOLD_CONTROL_GROUP_COUNT * sizeof(*storage));
    return true;
}

bool stronghold_control_groups_assign(
    StrongholdControlGroups *groups,
    uint8_t slot,
    const uint32_t *unit_ids,
    size_t unit_count)
{
    if (!control_groups_valid(groups) ||
        slot >= STRONGHOLD_CONTROL_GROUP_COUNT ||
        unit_count > groups->unit_capacity ||
        (unit_count != 0u && unit_ids == NULL))
        return false;

    for (size_t i = 0u; i < unit_count; ++i) {
        for (size_t j = 0u; j < i; ++j) {
            if (unit_ids[i] == unit_ids[j])
                return false;
        }
    }

    uint32_t *destination =
        groups->storage + (size_t)slot * groups->unit_capacity;
    if (unit_count != 0u)
        memmove(destination, unit_ids, unit_count * sizeof(*destination));
    groups->counts[slot] = (uint16_t)unit_count;
    groups->assigned_mask |= (uint16_t)(1u << slot);
    return true;
}

bool stronghold_control_groups_get(
    const StrongholdControlGroups *groups,
    uint8_t slot,
    const uint32_t **unit_ids,
    size_t *unit_count)
{
    if (unit_ids != NULL)
        *unit_ids = NULL;
    if (unit_count != NULL)
        *unit_count = 0u;

    if (!control_groups_valid(groups) ||
        slot >= STRONGHOLD_CONTROL_GROUP_COUNT ||
        unit_ids == NULL || unit_count == NULL ||
        (groups->assigned_mask & (uint16_t)(1u << slot)) == 0u)
        return false;

    *unit_ids = groups->storage + (size_t)slot * groups->unit_capacity;
    *unit_count = groups->counts[slot];
    return true;
}

bool stronghold_control_groups_clear(
    StrongholdControlGroups *groups,
    uint8_t slot)
{
    if (!control_groups_valid(groups) ||
        slot >= STRONGHOLD_CONTROL_GROUP_COUNT)
        return false;

    uint32_t *destination =
        groups->storage + (size_t)slot * groups->unit_capacity;
    memset(destination, 0, groups->unit_capacity * sizeof(*destination));
    groups->counts[slot] = 0u;
    groups->assigned_mask &= (uint16_t)~(uint16_t)(1u << slot);
    return true;
}
