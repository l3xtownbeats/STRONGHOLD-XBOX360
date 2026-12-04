#ifndef STRONGHOLD_CONSTRUCTION_SIM_H
#define STRONGHOLD_CONSTRUCTION_SIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../xbox360/build_order_queue.h"

enum {
    STRONGHOLD_CONSTRUCTION_MAX_BUILDINGS = 128,
    STRONGHOLD_CONSTRUCTION_MAX_BUILDERS = 128
};

typedef enum {
    STRONGHOLD_CONSTRUCTION_OK = 0,
    STRONGHOLD_CONSTRUCTION_INVALID_ARGUMENT,
    STRONGHOLD_CONSTRUCTION_INVALID_STATE,
    STRONGHOLD_CONSTRUCTION_QUEUE_EMPTY,
    STRONGHOLD_CONSTRUCTION_NO_BUILDERS,
    STRONGHOLD_CONSTRUCTION_OCCUPIED_TILE,
    STRONGHOLD_CONSTRUCTION_CAPACITY_EXCEEDED,
    STRONGHOLD_CONSTRUCTION_QUEUE_FAILURE,
    STRONGHOLD_CONSTRUCTION_ECONOMY_FAILURE
} StrongholdConstructionStatus;

typedef struct {
    uint32_t order_id;
    uint16_t blueprint_id;
    uint32_t target_tile;
    uint8_t rotation;
    const StrongholdResourceAmount *costs;
    size_t cost_count;
    uint64_t required_work;
} StrongholdConstructionSpec;

typedef struct {
    uint32_t order_id;
    uint16_t blueprint_id;
    uint32_t target_tile;
    uint8_t rotation;
    uint64_t work_required;
} StrongholdCompletedBuilding;

typedef struct {
    StrongholdInventory inventory;
    StrongholdBuildOrderQueue queue;
    StrongholdBuildOrder orders[STRONGHOLD_BUILD_QUEUE_MAX_ORDERS];
    uint64_t queued_work_required[STRONGHOLD_BUILD_QUEUE_MAX_ORDERS];
    StrongholdCompletedBuilding buildings[STRONGHOLD_CONSTRUCTION_MAX_BUILDINGS];
    uint32_t building_count;
    uint16_t builder_count;
    uint32_t work_per_builder_tick;
    uint32_t active_order_id;
    uint64_t active_work_done;
    uint64_t active_work_required;
} StrongholdConstructionWorld;

/*
 * Portable construction/economy integration. Resource costs, capacities and
 * work requirements are supplied by verified game data. This module does not
 * invent canonical Stronghold prices, storage limits or construction rates.
 */
StrongholdConstructionStatus stronghold_construction_init(
    StrongholdConstructionWorld *world,
    const uint32_t *resource_capacities,
    size_t capacity_count,
    uint16_t builder_count,
    uint32_t work_per_builder_tick);

StrongholdConstructionStatus stronghold_construction_set_builder_count(
    StrongholdConstructionWorld *world, uint16_t builder_count);

StrongholdConstructionStatus stronghold_construction_enqueue(
    StrongholdConstructionWorld *world,
    const StrongholdConstructionSpec *spec,
    StrongholdEconomyStatus *economy_status);

StrongholdConstructionStatus stronghold_construction_cancel(
    StrongholdConstructionWorld *world,
    uint32_t order_id,
    StrongholdEconomyStatus *economy_status);

/* One deterministic simulation tick; all assigned builders work in parallel. */
StrongholdConstructionStatus stronghold_construction_tick(
    StrongholdConstructionWorld *world);

bool stronghold_construction_validate(
    const StrongholdConstructionWorld *world);

const StrongholdCompletedBuilding *stronghold_construction_find_building(
    const StrongholdConstructionWorld *world,
    uint32_t order_id);

#endif
