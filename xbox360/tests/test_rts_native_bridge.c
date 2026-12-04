#include "rts_native_bridge.h"
#include "map_tiles.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    StrongholdNativeTransactionDecision build_decision;
    StrongholdNativeTransactionDecision unit_decision;
    uint32_t build_calls;
    uint32_t unit_calls;
    uint32_t last_build_id;
    uint32_t last_unit_id;
    uint64_t last_unit_sequence;
    StrongholdInventory *inventory_to_corrupt;
    bool corrupt_reservation_on_accept;
} CallbackFixture;

static StrongholdNativeTransactionDecision commit_build(
    void *context, const StrongholdBuildOrder *order)
{
    CallbackFixture *fixture = (CallbackFixture *)context;
    assert(fixture != NULL && order != NULL);
    ++fixture->build_calls;
    fixture->last_build_id = order->order_id;
    if (fixture->build_decision == STRONGHOLD_NATIVE_TX_ACCEPTED &&
        fixture->corrupt_reservation_on_accept &&
        fixture->inventory_to_corrupt != NULL) {
        fixture->inventory_to_corrupt->reserved[0] = 0u;
    }
    return fixture->build_decision;
}

static StrongholdNativeTransactionDecision commit_unit(
    void *context, const StrongholdRtsUnitOrder *order)
{
    CallbackFixture *fixture = (CallbackFixture *)context;
    assert(fixture != NULL && order != NULL);
    ++fixture->unit_calls;
    fixture->last_unit_id = order->unit_id;
    fixture->last_unit_sequence = order->sequence;
    return fixture->unit_decision;
}

typedef struct {
    StrongholdBuildOrderQueue build_queue;
    StrongholdBuildOrder build_storage[8];
    StrongholdInventory inventory;
    StrongholdRtsUnitOrderQueue unit_queue;
    StrongholdRtsUnitOrder unit_storage[16];
    StrongholdRtsNativeBridge bridge;
    CallbackFixture callbacks;
} Fixture;

static void setup(Fixture *fixture)
{
    memset(fixture, 0, sizeof(*fixture));
    uint32_t capacities[STRONGHOLD_ECONOMY_RESOURCE_SLOTS];
    for (size_t i = 0u; i < STRONGHOLD_ECONOMY_RESOURCE_SLOTS; ++i)
        capacities[i] = 100u;
    assert(stronghold_inventory_init(
        &fixture->inventory, capacities,
        STRONGHOLD_ECONOMY_RESOURCE_SLOTS) == STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(
        &fixture->inventory, 0u, 40u) == STRONGHOLD_ECONOMY_OK);
    assert(stronghold_build_queue_init(
        &fixture->build_queue, fixture->build_storage, 8u) ==
        STRONGHOLD_BUILD_QUEUE_OK);
    assert(stronghold_rts_unit_order_queue_init(
        &fixture->unit_queue, fixture->unit_storage, 16u));
    fixture->callbacks.build_decision = STRONGHOLD_NATIVE_TX_RETRY;
    fixture->callbacks.unit_decision = STRONGHOLD_NATIVE_TX_RETRY;
    fixture->callbacks.inventory_to_corrupt = &fixture->inventory;
    assert(stronghold_rts_native_bridge_init(
        &fixture->bridge, &fixture->build_queue, &fixture->inventory,
        &fixture->unit_queue, commit_build, commit_unit,
        &fixture->callbacks));
}

static void enqueue_build(Fixture *fixture, uint32_t order_id)
{
    const StrongholdResourceAmount cost = {
        .resource_id = 0u, .amount = 5u
    };
    const StrongholdBuildOrderSpec spec = {
        .order_id = order_id,
        .blueprint_id = 77u,
        .target_tile = 40200u,
        .rotation = 1u,
        .costs = &cost,
        .cost_count = 1u
    };
    StrongholdEconomyStatus economy = STRONGHOLD_ECONOMY_INVALID_ARGUMENT;
    assert(stronghold_build_queue_enqueue(
        &fixture->build_queue, &fixture->inventory,
        &spec, &economy) == STRONGHOLD_BUILD_QUEUE_OK);
    assert(economy == STRONGHOLD_ECONOMY_OK);
}

static void test_build_retry_then_commit(void)
{
    Fixture fixture;
    setup(&fixture);
    enqueue_build(&fixture, 100u);

    uint32_t quantity = 0u, reserved = 0u, available = 0u;
    assert(stronghold_inventory_get(
        &fixture.inventory, 0u, &quantity, &reserved, &available, NULL));
    assert(quantity == 40u && reserved == 5u && available == 35u);

    StrongholdNativeBridgeResult result =
        stronghold_rts_native_bridge_dispatch_build(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_RETRY);
    assert(result.order_id == 100u);
    assert(fixture.callbacks.build_calls == 1u);
    const StrongholdBuildOrder *active =
        stronghold_build_queue_active(&fixture.build_queue);
    assert(active != NULL && active->order_id == 100u);
    assert(stronghold_inventory_get(
        &fixture.inventory, 0u, &quantity, &reserved, &available, NULL));
    assert(quantity == 40u && reserved == 5u && available == 35u);

    fixture.callbacks.build_decision = STRONGHOLD_NATIVE_TX_ACCEPTED;
    result = stronghold_rts_native_bridge_dispatch_build(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_COMMITTED);
    assert(result.order_id == 100u);
    assert(stronghold_build_queue_find(&fixture.build_queue, 100u) == NULL);
    assert(stronghold_inventory_get(
        &fixture.inventory, 0u, &quantity, &reserved, &available, NULL));
    assert(quantity == 35u && reserved == 0u && available == 35u);

    result = stronghold_rts_native_bridge_dispatch_build(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_IDLE);
}

static void test_rejected_build_releases_reservation(void)
{
    Fixture fixture;
    setup(&fixture);
    enqueue_build(&fixture, 101u);
    fixture.callbacks.build_decision = STRONGHOLD_NATIVE_TX_REJECTED;

    const StrongholdNativeBridgeResult result =
        stronghold_rts_native_bridge_dispatch_build(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_REJECTED);
    assert(stronghold_build_queue_find(&fixture.build_queue, 101u) == NULL);

    uint32_t quantity = 0u, reserved = 0u, available = 0u;
    assert(stronghold_inventory_get(
        &fixture.inventory, 0u, &quantity, &reserved, &available, NULL));
    assert(quantity == 40u && reserved == 0u && available == 40u);
}

static void test_unknown_build_decision_fails_closed(void)
{
    Fixture fixture;
    setup(&fixture);
    enqueue_build(&fixture, 102u);
    fixture.callbacks.build_decision =
        (StrongholdNativeTransactionDecision)99;

    const StrongholdNativeBridgeResult result =
        stronghold_rts_native_bridge_dispatch_build(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_UNKNOWN_DECISION);
    assert(fixture.bridge.faulted);
    assert(stronghold_build_queue_active(&fixture.build_queue) != NULL);
    result = stronghold_rts_native_bridge_dispatch_build(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED);
    assert(fixture.callbacks.build_calls == 1u);

    uint32_t quantity = 0u, reserved = 0u;
    assert(stronghold_inventory_get(
        &fixture.inventory, 0u, &quantity, &reserved, NULL, NULL));
    assert(quantity == 40u && reserved == 5u);
}


static void test_ledger_divergence_latches_bridge(void)
{
    Fixture fixture;
    setup(&fixture);
    enqueue_build(&fixture, 103u);
    /* Simulate an out-of-band inventory mutation before native dispatch. */
    fixture.inventory.reserved[0] = 0u;

    StrongholdNativeBridgeResult result =
        stronghold_rts_native_bridge_dispatch_build(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED);
    assert(fixture.bridge.faulted);
    assert(fixture.callbacks.build_calls == 0u);

    result = stronghold_rts_native_bridge_dispatch_build(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED);
    assert(fixture.callbacks.build_calls == 0u);
}



static void test_post_commit_ledger_failure_latches_bridge(void)
{
    Fixture fixture;
    setup(&fixture);
    enqueue_build(&fixture, 104u);
    fixture.callbacks.build_decision = STRONGHOLD_NATIVE_TX_ACCEPTED;
    fixture.callbacks.corrupt_reservation_on_accept = true;

    const StrongholdNativeBridgeResult result =
        stronghold_rts_native_bridge_dispatch_build(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED);
    assert(fixture.bridge.faulted);
    assert(fixture.callbacks.build_calls == 1u);
    /* Native transaction may already be committed: never call it twice. */
    assert(stronghold_build_queue_active(&fixture.build_queue) != NULL);
    assert(fixture.build_queue.slots[0].state == STRONGHOLD_BUILD_ORDER_ACTIVE);
}


static void push_unit_order(
    Fixture *fixture, uint32_t unit_id, uint32_t tile,
    uint64_t sequence, StrongholdRtsOrderMode mode)
{
    StrongholdRtsUnitOrderQueue *queue = &fixture->unit_queue;
    assert(queue->count < queue->capacity);
    uint32_t tail = queue->head + queue->count;
    if (tail >= queue->capacity)
        tail -= queue->capacity;
    queue->slots[tail] = (StrongholdRtsUnitOrder){
        .unit_id = unit_id,
        .target_tile = tile,
        .sequence = sequence,
        .group_slot = 1u,
        .order_mode = mode
    };
    ++queue->count;
    queue->next_sequence = sequence + 1u;
}

static void test_unit_retry_then_acknowledge(void)
{
    Fixture fixture;
    setup(&fixture);
    push_unit_order(&fixture, 9001u, 40200u, 1u,
                    STRONGHOLD_RTS_ORDER_MOVE);

    StrongholdNativeBridgeResult result =
        stronghold_rts_native_bridge_dispatch_unit_order(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_RETRY);
    assert(result.unit_id == 9001u && result.sequence == 1u);
    assert(fixture.unit_queue.count == 1u);
    assert(fixture.callbacks.unit_calls == 1u);

    fixture.callbacks.unit_decision = STRONGHOLD_NATIVE_TX_ACCEPTED;
    result = stronghold_rts_native_bridge_dispatch_unit_order(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_COMMITTED);
    assert(fixture.unit_queue.count == 0u);
    assert(fixture.callbacks.unit_calls == 2u);
}

static void test_unit_rejection_and_invalid_order(void)
{
    Fixture fixture;
    setup(&fixture);
    push_unit_order(&fixture, 9002u, 40200u, 1u,
                    STRONGHOLD_RTS_ORDER_PATROL_HOLD);
    fixture.callbacks.unit_decision = STRONGHOLD_NATIVE_TX_REJECTED;

    StrongholdNativeBridgeResult result =
        stronghold_rts_native_bridge_dispatch_unit_order(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_REJECTED);
    assert(fixture.unit_queue.count == 0u);

    push_unit_order(&fixture, 9003u,
        STRONGHOLD_MAP_SERIALIZED_TILE_COUNT, 2u,
        STRONGHOLD_RTS_ORDER_MOVE);
    const uint32_t calls_before = fixture.callbacks.unit_calls;
    result = stronghold_rts_native_bridge_dispatch_unit_order(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_INVALID_ORDER);
    assert(fixture.callbacks.unit_calls == calls_before);
    assert(fixture.unit_queue.count == 1u);
}


static void test_unknown_unit_decision_latches_bridge(void)
{
    Fixture fixture;
    setup(&fixture);
    push_unit_order(&fixture, 9004u, 40200u, 1u,
                    STRONGHOLD_RTS_ORDER_MOVE);
    fixture.callbacks.unit_decision =
        (StrongholdNativeTransactionDecision)99;

    StrongholdNativeBridgeResult result =
        stronghold_rts_native_bridge_dispatch_unit_order(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_UNKNOWN_DECISION);
    assert(fixture.bridge.faulted);
    assert(fixture.unit_queue.count == 1u);

    result = stronghold_rts_native_bridge_dispatch_unit_order(&fixture.bridge);
    assert(result.status == STRONGHOLD_NATIVE_BRIDGE_LEDGER_DIVERGED);
    assert(fixture.callbacks.unit_calls == 1u);
}


static void test_bounded_unit_batch(void)
{
    Fixture fixture;
    setup(&fixture);
    push_unit_order(&fixture, 9101u, 40200u, 1u,
                    STRONGHOLD_RTS_ORDER_MOVE);
    push_unit_order(&fixture, 9102u, 40201u, 2u,
                    STRONGHOLD_RTS_ORDER_ATTACK_CHASE);
    fixture.callbacks.unit_decision = STRONGHOLD_NATIVE_TX_ACCEPTED;

    const StrongholdNativeBridgeBatchResult batch =
        stronghold_rts_native_bridge_dispatch_unit_batch(
            &fixture.bridge, 1u);
    assert(batch.accepted == 1u);
    assert(batch.rejected == 0u);
    assert(batch.remaining == 1u);
    assert(batch.stop_status == STRONGHOLD_NATIVE_BRIDGE_COMMITTED);
    assert(fixture.unit_queue.count == 1u);
}

static void test_init_rejects_missing_native_callbacks(void)
{
    Fixture fixture;
    setup(&fixture);
    StrongholdRtsNativeBridge bridge;
    assert(!stronghold_rts_native_bridge_init(
        &bridge, &fixture.build_queue, &fixture.inventory,
        &fixture.unit_queue, NULL, commit_unit, &fixture.callbacks));
    assert(bridge.build_queue == NULL);
    assert(bridge.commit_build == NULL);
}

int main(void)
{
    test_build_retry_then_commit();
    test_rejected_build_releases_reservation();
    test_unknown_build_decision_fails_closed();
    test_ledger_divergence_latches_bridge();
    test_post_commit_ledger_failure_latches_bridge();
    test_unit_retry_then_acknowledge();
    test_unit_rejection_and_invalid_order();
    test_unknown_unit_decision_latches_bridge();
    test_bounded_unit_batch();
    test_init_rejects_missing_native_callbacks();
    puts("RTS native engine bridge tests: PASS");
    return 0;
}
