#ifndef STRONGHOLD_BUILD_ORDER_QUEUE_H
#define STRONGHOLD_BUILD_ORDER_QUEUE_H

#include <stdint.h>
#include "economy_inventory.h"

enum { STRONGHOLD_BUILD_QUEUE_MAX_ORDERS = 32 };

typedef enum {
    STRONGHOLD_BUILD_ORDER_FREE = 0,
    STRONGHOLD_BUILD_ORDER_QUEUED,
    STRONGHOLD_BUILD_ORDER_ACTIVE
} StrongholdBuildOrderState;

typedef enum {
    STRONGHOLD_BUILD_QUEUE_OK = 0,
    STRONGHOLD_BUILD_QUEUE_INVALID_ARGUMENT,
    STRONGHOLD_BUILD_QUEUE_INVALID_STATE,
    STRONGHOLD_BUILD_QUEUE_FULL,
    STRONGHOLD_BUILD_QUEUE_DUPLICATE_ID,
    STRONGHOLD_BUILD_QUEUE_NOT_FOUND,
    STRONGHOLD_BUILD_QUEUE_EMPTY,
    STRONGHOLD_BUILD_QUEUE_ACTIVE_EXISTS,
    STRONGHOLD_BUILD_QUEUE_NOT_ACTIVE,
    STRONGHOLD_BUILD_QUEUE_ECONOMY_FAILURE,
    STRONGHOLD_BUILD_QUEUE_SEQUENCE_EXHAUSTED
} StrongholdBuildQueueStatus;

typedef struct {
    uint32_t order_id;
    uint64_t sequence;
    uint16_t blueprint_id;
    uint32_t target_tile;
    uint8_t rotation;
    uint8_t cost_count;
    StrongholdBuildOrderState state;
    StrongholdResourceAmount costs[STRONGHOLD_ECONOMY_RESOURCE_SLOTS];
} StrongholdBuildOrder;

typedef struct {
    uint32_t order_id;
    uint16_t blueprint_id;
    uint32_t target_tile;
    uint8_t rotation;
    const StrongholdResourceAmount *costs;
    size_t cost_count;
} StrongholdBuildOrderSpec;

/* Caller-owned bounded queue; mutations belong to the single game-logic thread. */
typedef struct {
    StrongholdBuildOrder *slots;
    uint32_t capacity;
    uint64_t next_sequence;
} StrongholdBuildOrderQueue;

StrongholdBuildQueueStatus stronghold_build_queue_init(
    StrongholdBuildOrderQueue *queue, StrongholdBuildOrder *storage,
    uint32_t capacity);
StrongholdBuildQueueStatus stronghold_build_queue_enqueue(
    StrongholdBuildOrderQueue *queue, StrongholdInventory *inventory,
    const StrongholdBuildOrderSpec *spec,
    StrongholdEconomyStatus *economy_status);
StrongholdBuildQueueStatus stronghold_build_queue_start_next(
    StrongholdBuildOrderQueue *queue, uint32_t *order_id);
StrongholdBuildQueueStatus stronghold_build_queue_complete(
    StrongholdBuildOrderQueue *queue, StrongholdInventory *inventory,
    uint32_t order_id, StrongholdEconomyStatus *economy_status);
StrongholdBuildQueueStatus stronghold_build_queue_cancel(
    StrongholdBuildOrderQueue *queue, StrongholdInventory *inventory,
    uint32_t order_id, StrongholdEconomyStatus *economy_status);
const StrongholdBuildOrder *stronghold_build_queue_find(
    const StrongholdBuildOrderQueue *queue, uint32_t order_id);
const StrongholdBuildOrder *stronghold_build_queue_active(
    const StrongholdBuildOrderQueue *queue);
bool stronghold_build_queue_validate(
    const StrongholdBuildOrderQueue *queue);

#endif
