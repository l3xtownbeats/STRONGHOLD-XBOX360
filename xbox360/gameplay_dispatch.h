#ifndef STRONGHOLD_GAMEPLAY_DISPATCH_H
#define STRONGHOLD_GAMEPLAY_DISPATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pad_commands.h"
#include "unit_selection.h"

typedef enum {
    STRONGHOLD_SQUAD_ORDER_HOLD = 0,
    STRONGHOLD_SQUAD_ORDER_PATROL,
    STRONGHOLD_SQUAD_ORDER_ATTACK
} StrongholdSquadOrder;

typedef enum {
    STRONGHOLD_DISPATCH_NOOP = 0,
    STRONGHOLD_DISPATCH_CANCELLED,
    STRONGHOLD_DISPATCH_GROUP_SELECTED,
    STRONGHOLD_DISPATCH_EMPTY_GROUP,
    STRONGHOLD_DISPATCH_BUILD_COMMITTED,
    STRONGHOLD_DISPATCH_BUILD_REJECTED,
    STRONGHOLD_DISPATCH_ORDER_ISSUED,
    STRONGHOLD_DISPATCH_ORDER_REJECTED,
    STRONGHOLD_DISPATCH_INVALID_ARGUMENT,
    STRONGHOLD_DISPATCH_MISSING_HOST,
    STRONGHOLD_DISPATCH_AMBIGUOUS
} StrongholdGameplayDispatchStatus;

/*
 * place_build MUST revalidate the complete footprint and atomically perform
 * the original placement/economy transaction. It must not trust a stale UI
 * preview. issue_squad_order must copy/consume IDs before returning if it
 * queues asynchronous work.
 */
typedef struct {
    void *user;
    bool (*place_build)(void *user, StrongholdTemplateKind kind,
                        uint32_t target_tile, uint8_t rotation);
    bool (*issue_squad_order)(void *user, const uint32_t *unit_ids,
                              size_t unit_count, uint32_t target_tile,
                              StrongholdSquadOrder order);
} StrongholdGameplayHost;

/* Group slots are 1-based in pad output and 0-based in the group store. */
StrongholdGameplayDispatchStatus stronghold_gameplay_dispatch(
    const StrongholdGameplayHost *host,
    const StrongholdPadCommandOutput *command,
    StrongholdUnitSelection *selection,
    const StrongholdControlGroups *groups,
    const StrongholdUnitRoster *roster,
    uint8_t player_owner,
    uint32_t focus_tile,
    uint8_t build_rotation);

#endif
