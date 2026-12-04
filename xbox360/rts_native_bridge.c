#include "rts_native_bridge.h"

#include <string.h>

#include "map_tiles.h"

static StrongholdNativeBridgeResult result_init(void)
{
    return (StrongholdNativeBridgeResult){
        .status = STRONGHOLD_NATIVE_BRIDGE_INVALID_ARGUMENT,
        .build_queue_status = STRONGHOLD_BUILD_QUEUE_INVALID_ARGUMENT,
        .economy_status = STRONGHOLD_ECONOMY_INVALID_ARGUMENT
    };
}

static bool build_reservation_is_valid(
    const StrongholdBuildOrder *order,
    const StrongholdInventory *inventory)
{
    if (order == NULL || !stronghold_inventory_validate(inventory))
        return false;
    for (uint32_t i = 0u; i < order->cost_count; ++i) {
        uint32_t quantity = 0u;
        uint32_t reserved = 0u;
        if (!stronghold_inventory_get(
                inventory, order->costs[i].resource_id,
                &quantity, &reserved, NULL, NULL) ||
            reserved < order->costs[i].amount)
            return false;
    }
    return true;
}

static bool valid_unit_order(
    const StrongholdRtsUnitOrder *order, uint64_t next_sequence)
{
    if (order == NULL || order->unit_id == 0u || order->sequence == 0u ||
        next_sequence == 0u || order->sequence >= next_sequence ||
        order->group_slot >= STRONGHOLD_CONTROL_GROUP_COUNT ||
        (order->order_mode != STRONGHOLD_RTS_ORDER_MOVE &&
         order->order_mode != STRONGHOLD_RTS_ORDER_PATROL_HOLD &&
         order->order_mode != STRONGHOLD_RTS_ORDER_ATTACK_CHASE))
        return false;

    StrongholdMapTilePosition position;
    return stronghold_map_tile_position(order->target_tile, &position);
}

bool stronghold_rts_native_bridge_init(
    StrongholdRtsNativeBridge *bridge,
    StrongholdBuildOrderQueue *build_queue,
    StrongholdInventory *inventory,
    StrongholdRtsUnitOrderQueue *unit_orders,
    StrongholdNativeBuildCommit commit_build,
    StrongholdNativeUnitOrderCommit commit_unit_order,
    void *callback_context)
{
    if (bridge == NULL)
        return false;
    memset(bridge, 0, sizeof(*bridge));
    if (build_queue == NULL || inventory == NULL || unit_orders == NULL ||
        commit_build == NULL || commit_unit_order == NULL ||
        !stronghold_inventory_validate(inventory) ||
        unit_orders->slots == NULL || unit_orders->capacity == 0u ||
        unit_orders->capacity > STRONGHOLD_RTS_UNIT_ORDER_MAX_CAPACITY ||
        unit_orders->head >= unit_orders->capacity ||
        unit_orders->count > unit_orders->capacity ||
        unit_orders->next_sequence == 0u ||
        !stronghold_build_queue_validate(build_queue))
        return false;

    bridge->build_queue = build_queue;
    bridge->inventory = inventory;
    bridge->unit_orders = unit_orders;
    bridge->commit_build = commit_build;
    bridge->commit_unit_order = commit_unit_order;
    bridge->callback_context = callback_context;
    return true;
}

StrongholdNativeBridgeResult stronghold_rts_native_bridge_dispatch_build(
    StrongholdRtsNativeBridge *bridge)
{
    StrongholdNativeBridgeResult result = result_init();
    if (bridge == NULL || bridge->build_queue == NULL ||
        bridge->inventory == NULL || bridge->commit_build == NULL)
        return result;
    if (bridge->faulted) {
        result.status = STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED;
        return result;
    }

    const StrongholdBuildOrder *order =
        stronghold_build_queue_active(bridge->build_queue);
    if (order == NULL) {
        uint32_t order_id = 0u;
        result.build_queue_status = stronghold_build_queue_start_next(
            bridge->build_queue, &order_id);
        if (result.build_queue_status == STRONGHOLD_BUILD_QUEUE_EMPTY) {
            result.status = STRONGHOLD_NATIVE_BRIDGE_IDLE;
            return result;
        }
        if (result.build_queue_status != STRONGHOLD_BUILD_QUEUE_OK) {
            result.status = STRONGHOLD_NATIVE_BRIDGE_QUEUE_FAILURE;
            return result;
        }
        order = stronghold_build_queue_find(bridge->build_queue, order_id);
    } else {
        result.build_queue_status = STRONGHOLD_BUILD_QUEUE_ACTIVE_EXISTS;
    }

    if (order == NULL || order->state != STRONGHOLD_BUILD_ORDER_ACTIVE ||
        order->order_id == 0u || order->blueprint_id == 0u ||
        order->rotation > 3u) {
        result.status = STRONGHOLD_NATIVE_BRIDGE_QUEUE_FAILURE;
        return result;
    }
    result.order_id = order->order_id;

    if (!build_reservation_is_valid(order, bridge->inventory)) {
        bridge->faulted = true;
        result.status = STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED;
        return result;
    }

    const StrongholdBuildOrder order_snapshot = *order;
    const StrongholdNativeTransactionDecision decision =
        bridge->commit_build(bridge->callback_context, &order_snapshot);
    if (decision == STRONGHOLD_NATIVE_TX_RETRY) {
        result.status = STRONGHOLD_NATIVE_BRIDGE_RETRY;
        return result;
    }
    if (decision == STRONGHOLD_NATIVE_TX_REJECTED) {
        result.build_queue_status = stronghold_build_queue_cancel(
            bridge->build_queue, bridge->inventory, order_snapshot.order_id,
            &result.economy_status);
        result.status = result.build_queue_status == STRONGHOLD_BUILD_QUEUE_OK
            ? STRONGHOLD_NATIVE_BRIDGE_REJECTED
            : STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED;
        if (result.status == STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED)
            bridge->faulted = true;
        return result;
    }
    if (decision != STRONGHOLD_NATIVE_TX_ACCEPTED) {
        bridge->faulted = true;
        result.status = STRONGHOLD_NATIVE_BRIDGE_UNKNOWN_DECISION;
        return result;
    }

    result.build_queue_status = stronghold_build_queue_complete(
        bridge->build_queue, bridge->inventory, order_snapshot.order_id,
        &result.economy_status);
    result.status = result.build_queue_status == STRONGHOLD_BUILD_QUEUE_OK
        ? STRONGHOLD_NATIVE_BRIDGE_COMMITTED
        : STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED;
    if (result.status == STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED)
        bridge->faulted = true;
    return result;
}

StrongholdNativeBridgeResult stronghold_rts_native_bridge_dispatch_unit_order(
    StrongholdRtsNativeBridge *bridge)
{
    StrongholdNativeBridgeResult result = result_init();
    if (bridge == NULL || bridge->unit_orders == NULL ||
        bridge->commit_unit_order == NULL)
        return result;
    if (bridge->faulted) {
        result.status = STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED;
        return result;
    }

    if (bridge->unit_orders->slots == NULL ||
        bridge->unit_orders->capacity == 0u ||
        bridge->unit_orders->capacity > STRONGHOLD_RTS_UNIT_ORDER_MAX_CAPACITY ||
        bridge->unit_orders->head >= bridge->unit_orders->capacity ||
        bridge->unit_orders->count > bridge->unit_orders->capacity ||
        bridge->unit_orders->next_sequence == 0u) {
        return result;
    }

    StrongholdRtsUnitOrder order = {0};
    if (!stronghold_rts_unit_order_queue_peek(bridge->unit_orders, &order)) {
        if (bridge->unit_orders->count == 0u)
            result.status = STRONGHOLD_NATIVE_BRIDGE_IDLE;
        return result;
    }
    result.unit_id = order.unit_id;
    result.sequence = order.sequence;
    if (!valid_unit_order(
            &order, bridge->unit_orders->next_sequence)) {
        result.status = STRONGHOLD_NATIVE_BRIDGE_INVALID_ORDER;
        return result;
    }

    const StrongholdNativeTransactionDecision decision =
        bridge->commit_unit_order(bridge->callback_context, &order);
    if (decision == STRONGHOLD_NATIVE_TX_RETRY) {
        result.status = STRONGHOLD_NATIVE_BRIDGE_RETRY;
        return result;
    }
    if (decision != STRONGHOLD_NATIVE_TX_ACCEPTED &&
        decision != STRONGHOLD_NATIVE_TX_REJECTED) {
        bridge->faulted = true;
        result.status = STRONGHOLD_NATIVE_BRIDGE_UNKNOWN_DECISION;
        return result;
    }

    StrongholdRtsUnitOrder acknowledged = {0};
    if (!stronghold_rts_unit_order_queue_pop(
            bridge->unit_orders, &acknowledged) ||
        acknowledged.sequence != order.sequence ||
        acknowledged.unit_id != order.unit_id) {
        bridge->faulted = true;
        result.status = STRONGHOLD_NATIVE_BRIDGE_QUEUE_FAILURE;
        return result;
    }
    result.status = decision == STRONGHOLD_NATIVE_TX_ACCEPTED
        ? STRONGHOLD_NATIVE_BRIDGE_COMMITTED
        : STRONGHOLD_NATIVE_BRIDGE_REJECTED;
    return result;
}

StrongholdNativeBridgeBatchResult
stronghold_rts_native_bridge_dispatch_unit_batch(
    StrongholdRtsNativeBridge *bridge,
    uint32_t maximum_orders)
{
    StrongholdNativeBridgeBatchResult batch = {
        .stop_status = STRONGHOLD_NATIVE_BRIDGE_IDLE
    };
    if (bridge == NULL || bridge->unit_orders == NULL ||
        bridge->commit_unit_order == NULL) {
        batch.stop_status = STRONGHOLD_NATIVE_BRIDGE_INVALID_ARGUMENT;
        return batch;
    }
    if (bridge->faulted) {
        batch.stop_status = STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED;
        batch.remaining = bridge->unit_orders->count;
        return batch;
    }

    for (uint32_t i = 0u; i < maximum_orders; ++i) {
        const StrongholdNativeBridgeResult result =
            stronghold_rts_native_bridge_dispatch_unit_order(bridge);
        batch.stop_status = result.status;
        if (result.status == STRONGHOLD_NATIVE_BRIDGE_COMMITTED) {
            ++batch.accepted;
            continue;
        }
        if (result.status == STRONGHOLD_NATIVE_BRIDGE_REJECTED) {
            ++batch.rejected;
            continue;
        }
        break;
    }
    batch.remaining = bridge->unit_orders->count;
    return batch;
}

const char *stronghold_rts_native_bridge_status_name(
    StrongholdNativeBridgeStatus status)
{
    switch (status) {
    case STRONGHOLD_NATIVE_BRIDGE_INVALID_ARGUMENT: return "invalid_argument";
    case STRONGHOLD_NATIVE_BRIDGE_IDLE: return "idle";
    case STRONGHOLD_NATIVE_BRIDGE_RETRY: return "retry";
    case STRONGHOLD_NATIVE_BRIDGE_COMMITTED: return "committed";
    case STRONGHOLD_NATIVE_BRIDGE_REJECTED: return "rejected";
    case STRONGHOLD_NATIVE_BRIDGE_QUEUE_FAILURE: return "queue_failure";
    case STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED: return "ledger_diverged";
    case STRONGHOLD_NATIVE_BRIDGE_INVALID_ORDER: return "invalid_order";
    case STRONGHOLD_NATIVE_BRIDGE_UNKNOWN_DECISION: return "unknown_decision";
    default: return "unknown_status";
    }
}
