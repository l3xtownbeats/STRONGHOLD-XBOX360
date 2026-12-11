#ifndef STRONGHOLD_CONTROL_GROUPS_H
#define STRONGHOLD_CONTROL_GROUPS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_CONTROL_GROUP_COUNT = 10,
    STRONGHOLD_CONTROL_GROUP_MAX_UNITS = 200
};

typedef struct {
    uint32_t *storage;
    size_t unit_capacity;
    size_t storage_count;
    uint16_t counts[STRONGHOLD_CONTROL_GROUP_COUNT];
    uint16_t assigned_mask;
} StrongholdControlGroups;

bool stronghold_control_groups_init(
    StrongholdControlGroups *groups,
    uint32_t *storage,
    size_t storage_count,
    size_t unit_capacity);

bool stronghold_control_groups_assign(
    StrongholdControlGroups *groups,
    uint8_t slot,
    const uint32_t *unit_ids,
    size_t unit_count);

bool stronghold_control_groups_get(
    const StrongholdControlGroups *groups,
    uint8_t slot,
    const uint32_t **unit_ids,
    size_t *unit_count);

bool stronghold_control_groups_clear(
    StrongholdControlGroups *groups,
    uint8_t slot);

#endif
