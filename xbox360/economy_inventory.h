#ifndef STRONGHOLD_ECONOMY_INVENTORY_H
#define STRONGHOLD_ECONOMY_INVENTORY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { STRONGHOLD_ECONOMY_RESOURCE_SLOTS = 32 };

typedef enum {
    STRONGHOLD_ECONOMY_OK = 0,
    STRONGHOLD_ECONOMY_INVALID_ARGUMENT,
    STRONGHOLD_ECONOMY_INVALID_STATE,
    STRONGHOLD_ECONOMY_INVALID_RESOURCE,
    STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE,
    STRONGHOLD_ECONOMY_CAPACITY_EXCEEDED,
    STRONGHOLD_ECONOMY_ARITHMETIC_OVERFLOW,
    STRONGHOLD_ECONOMY_DUPLICATE_RESOURCE
} StrongholdEconomyStatus;

/*
 * Runtime inventory ledger.
 *
 * quantity: total stock held in a storage network.
 * reserved: stock committed to an unfinished order/building but not yet spent.
 * capacity: maximum stock allowed by the storage network.
 *
 * The inventory layer does not decide resource names, production rates, food
 * consumption, taxes, prices or building costs. Those are game-data rules and
 * must be supplied by a version-verified Stronghold rules table.
 */
typedef struct {
    uint32_t quantity[STRONGHOLD_ECONOMY_RESOURCE_SLOTS];
    uint32_t reserved[STRONGHOLD_ECONOMY_RESOURCE_SLOTS];
    uint32_t capacity[STRONGHOLD_ECONOMY_RESOURCE_SLOTS];
} StrongholdInventory;

/*
 * One atomic stock transaction:
 *  1. consume is taken from unreserved stock;
 *  2. produce is added to the resulting quantity.
 * A resource may appear at most once per transaction.
 */
typedef struct {
    uint8_t resource_id;
    uint32_t consume;
    uint32_t produce;
} StrongholdResourceDelta;

/* Initializes a fresh ledger with explicit capacities for all resource slots. */
StrongholdEconomyStatus stronghold_inventory_init(
    StrongholdInventory *inventory,
    const uint32_t *capacities,
    size_t capacity_count);

/* Changes one storage capacity; rejects a limit below already-held stock. */
StrongholdEconomyStatus stronghold_inventory_set_capacity(
    StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t capacity);

/* Adds or consumes unreserved stock. Zero-amount operations are valid no-ops. */
StrongholdEconomyStatus stronghold_inventory_add(
    StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t amount);

StrongholdEconomyStatus stronghold_inventory_consume(
    StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t amount);

/* Reserve for build queues/orders, then either commit (spend) or release (cancel). */
StrongholdEconomyStatus stronghold_inventory_reserve(
    StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t amount);

StrongholdEconomyStatus stronghold_inventory_release_reservation(
    StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t amount);

StrongholdEconomyStatus stronghold_inventory_commit_reservation(
    StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t amount);


/* Batch resource amounts used by atomic build/order reservation operations. */
typedef struct {
    uint8_t resource_id;
    uint32_t amount;
} StrongholdResourceAmount;

/* All resource slots are validated before any reservation is modified. */
StrongholdEconomyStatus stronghold_inventory_reserve_many(
    StrongholdInventory *inventory,
    const StrongholdResourceAmount *amounts,
    size_t amount_count);

StrongholdEconomyStatus stronghold_inventory_release_many(
    StrongholdInventory *inventory,
    const StrongholdResourceAmount *amounts,
    size_t amount_count);

StrongholdEconomyStatus stronghold_inventory_commit_many(
    StrongholdInventory *inventory,
    const StrongholdResourceAmount *amounts,
    size_t amount_count);

/* Atomically validates all deltas before changing any resource slot. */
StrongholdEconomyStatus stronghold_inventory_apply(
    StrongholdInventory *inventory,
    const StrongholdResourceDelta *deltas,
    size_t delta_count);

/* Read-only helpers; return false for an invalid ledger/resource/output pointer. */
bool stronghold_inventory_get(
    const StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t *quantity,
    uint32_t *reserved,
    uint32_t *available,
    uint32_t *capacity);

bool stronghold_inventory_validate(const StrongholdInventory *inventory);

#endif
