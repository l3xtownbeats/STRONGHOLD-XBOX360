#ifndef STRONGHOLD_RTS_NATIVE_BRIDGE_H
#define STRONGHOLD_RTS_NATIVE_BRIDGE_H

#include <stdbool.h>
#include <stdint.h>

#include "build_order_queue.h"
#include "rts_simulation.h"

/*
 * The original game runtime owns the actual building/unit data. Callbacks
 * perform one native transaction and return only after its outcome is known.
 * RETRY must guarantee that no engine-side mutation occurred.
 * REJECTED must guarantee that no engine-side mutation occurred.
 * ACCEPTED means the original engine transaction has committed.
 */
typedef enum {
    STRONGHOLD_NATIVE_TX_RETRY = 0,
    STRONGHOLD_NATIVE_TX_ACCEPTED,
    STRONGHOLD_NATIVE_TX_REJECTED
} StrongholdNativeTransactionDecision;

typedef StrongholdNativeTransactionDecision (*StrongholdNativeBuildCommit)(
    void *context, const StrongholdBuildOrder *order);

typedef StrongholdNativeTransactionDecision (*StrongholdNativeUnitOrderCommit)(
    void *context, const StrongholdRtsUnitOrder *order);

typedef enum {
    STRONGHOLD_NATIVE_BRIDGE_INVALID_ARGUMENT = 0,
    STRONGHOLD_NATIVE_BRIDGE_IDLE,
    STRONGHOLD_NATIVE_BRIDGE_RETRY,
    STRONGHOLD_NATIVE_BRIDGE_COMMITTED,
    STRONGHOLD_NATIVE_BRIDGE_REJECTED,
    STRONGHOLD_NATIVE_BRIDGE_QUEUE_FAILURE,
    STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED,
    STRONGHOLD_NATIVE_BRIDGE_INVALID_ORDER,
    STRONGHOLD_NATIVE_BRIDGE_UNKNOWN_DECISION
} StrongholdNativeBridgeStatus;

typedef struct {
    StrongholdNativeBridgeStatus status;
    StrongholdBuildQueueStatus build_queue_status;
    StrongholdEconomyStatus economy_status;
    uint32_t order_id;
    uint32_t unit_id;
    uint64_t sequence;
} StrongholdNativeBridgeResult;

typedef struct {
    StrongholdBuildOrderQueue *build_queue;
    StrongholdInventory *inventory;
    StrongholdRtsUnitOrderQueue *unit_orders;
    StrongholdNativeBuildCommit commit_build;
    StrongholdNativeUnitOrderCommit commit_unit_order;
    void *callback_context;
    bool faulted;
} StrongholdRtsNativeBridge;

/*
 * All queue and callback operations run on the single game-logic thread.
 * The bridge does not invent engine semantics or mutate original game data.
 * Both callbacks are mandatory; a partially wired bridge cannot initialize.
 */
bool stronghold_rts_native_bridge_init(
    StrongholdRtsNativeBridge *bridge,
    StrongholdBuildOrderQueue *build_queue,
    StrongholdInventory *inventory,
    StrongholdRtsUnitOrderQueue *unit_orders,
    StrongholdNativeBuildCommit commit_build,
    StrongholdNativeUnitOrderCommit commit_unit_order,
    void *callback_context);

/* Starts the oldest queued order, or retries the existing active order. */
StrongholdNativeBridgeResult stronghold_rts_native_bridge_dispatch_build(
    StrongholdRtsNativeBridge *bridge);

/*
 * Delivers one head unit order. RETRY leaves the record in the queue;
 * ACCEPTED and REJECTED acknowledge it. Invalid/unknown records are retained.
 */
StrongholdNativeBridgeResult stronghold_rts_native_bridge_dispatch_unit_order(
    StrongholdRtsNativeBridge *bridge);

/* Bounded per-tick delivery; stops at IDLE, RETRY or the first error. */
typedef struct {
    uint32_t accepted;
    uint32_t rejected;
    uint32_t remaining;
    StrongholdNativeBridgeStatus stop_status;
} StrongholdNativeBridgeBatchResult;

StrongholdNativeBridgeBatchResult stronghold_rts_native_bridge_dispatch_unit_batch(
    StrongholdRtsNativeBridge *bridge,
    uint32_t maximum_orders);

const char *stronghold_rts_native_bridge_status_name(
    StrongholdNativeBridgeStatus status);

#endif
