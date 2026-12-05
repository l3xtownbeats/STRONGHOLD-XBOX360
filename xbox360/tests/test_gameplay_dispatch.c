#include "gameplay_dispatch.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    unsigned build_calls, order_calls;
    bool build_accept, order_accept;
    StrongholdTemplateKind build_kind;
    uint32_t build_tile, order_tile;
    uint8_t build_rotation;
    StrongholdSquadOrder order;
    uint32_t copied_ids[8];
    size_t copied_count;
} FakeHost;

static bool fake_build(void *user, StrongholdTemplateKind kind,
                       uint32_t tile, uint8_t rotation)
{
    FakeHost *fake = (FakeHost *)user;
    ++fake->build_calls;
    fake->build_kind = kind;
    fake->build_tile = tile;
    fake->build_rotation = rotation;
    return fake->build_accept;
}

static bool fake_order(void *user, const uint32_t *ids, size_t count,
                       uint32_t tile, StrongholdSquadOrder order)
{
    FakeHost *fake = (FakeHost *)user;
    ++fake->order_calls;
    fake->order = order;
    fake->order_tile = tile;
    fake->copied_count = count;
    assert(count <= sizeof(fake->copied_ids) / sizeof(fake->copied_ids[0]));
    memcpy(fake->copied_ids, ids, count * sizeof(ids[0]));
    return fake->order_accept;
}

int main(void)
{
    uint32_t group_storage[STRONGHOLD_CONTROL_GROUP_COUNT * 4u];
    StrongholdControlGroups groups = {0};
    assert(stronghold_control_groups_init(&groups, group_storage,
        sizeof(group_storage) / sizeof(group_storage[0]), 4u));
    const uint32_t ids[] = { 101u, 205u };
    assert(stronghold_control_groups_assign(&groups, 0u, ids, 2u));

    const uint32_t roster_ids[] = { 101u, 205u, 309u };
    const uint16_t tile_x[] = { 10u, 11u, 12u };
    const uint16_t tile_y[] = { 20u, 21u, 22u };
    const uint16_t type_ids[] = { 1u, 1u, 2u };
    const uint8_t owners[] = { 0u, 0u, 1u };
    const uint8_t alive[] = { 1u, 1u, 1u };
    const StrongholdUnitRoster roster = {
        roster_ids, tile_x, tile_y, type_ids, owners, alive, 3u
    };
    uint32_t selected_ids[4];
    StrongholdUnitSelection selection = { selected_ids, 4u, 0u };

    FakeHost fake = {0};
    fake.build_accept = true;
    fake.order_accept = true;
    const StrongholdGameplayHost host = { &fake, fake_build, fake_order };
    StrongholdPadCommandOutput command = {0};

    command.actions = STRONGHOLD_ACTION_GROUP_NEXT;
    command.selected_group = 1u;
    assert(stronghold_gameplay_dispatch(&host, &command, &selection,
        &groups, &roster, 0u, 0u, 0u) == STRONGHOLD_DISPATCH_GROUP_SELECTED);
    assert(selection.count == 2u && selected_ids[0] == 101u && selected_ids[1] == 205u);

    command = (StrongholdPadCommandOutput){0};
    command.actions = STRONGHOLD_ACTION_CONFIRM;
    command.context = STRONGHOLD_PAD_CONTEXT_TEMPLATE;
    command.template_kind = STRONGHOLD_TEMPLATE_FARM;
    assert(stronghold_gameplay_dispatch(&host, &command, &selection,
        &groups, &roster, 0u, 1234u, 2u) == STRONGHOLD_DISPATCH_BUILD_COMMITTED);
    assert(fake.build_calls == 1u && fake.build_kind == STRONGHOLD_TEMPLATE_FARM &&
           fake.build_tile == 1234u && fake.build_rotation == 2u);

    fake.build_accept = false;
    assert(stronghold_gameplay_dispatch(&host, &command, &selection,
        &groups, &roster, 0u, 1235u, 1u) == STRONGHOLD_DISPATCH_BUILD_REJECTED);
    assert(fake.build_calls == 2u);

    command = (StrongholdPadCommandOutput){0};
    command.actions = STRONGHOLD_ACTION_CONFIRM;
    command.context = STRONGHOLD_PAD_CONTEXT_SQUAD;
    command.attack_mode = true;
    command.patrol_mode = true;
    assert(stronghold_gameplay_dispatch(&host, &command, &selection,
        &groups, &roster, 0u, 777u, 0u) == STRONGHOLD_DISPATCH_ORDER_ISSUED);
    assert(fake.order_calls == 1u && fake.order == STRONGHOLD_SQUAD_ORDER_ATTACK &&
           fake.order_tile == 777u && fake.copied_count == 2u);

    command.actions = STRONGHOLD_ACTION_CONFIRM | STRONGHOLD_ACTION_CANCEL;
    assert(stronghold_gameplay_dispatch(&host, &command, &selection,
        &groups, &roster, 0u, 777u, 0u) == STRONGHOLD_DISPATCH_CANCELLED);
    assert(fake.order_calls == 1u);

    command.actions = STRONGHOLD_ACTION_GROUP_NEXT | STRONGHOLD_ACTION_GROUP_PREV;
    assert(stronghold_gameplay_dispatch(&host, &command, &selection,
        &groups, &roster, 0u, 0u, 0u) == STRONGHOLD_DISPATCH_AMBIGUOUS);

    command.actions = STRONGHOLD_ACTION_GROUP_NEXT | STRONGHOLD_ACTION_CONFIRM;
    assert(stronghold_gameplay_dispatch(&host, &command, &selection,
        &groups, &roster, 0u, 0u, 0u) == STRONGHOLD_DISPATCH_AMBIGUOUS);

    command = (StrongholdPadCommandOutput){0};
    command.actions = STRONGHOLD_ACTION_GROUP_NEXT;
    command.selected_group = 2u;
    assert(stronghold_gameplay_dispatch(&host, &command, &selection,
        &groups, &roster, 0u, 0u, 0u) == STRONGHOLD_DISPATCH_EMPTY_GROUP);
    assert(selection.count == 0u);

    command = (StrongholdPadCommandOutput){0};
    command.actions = STRONGHOLD_ACTION_CONFIRM;
    command.context = STRONGHOLD_PAD_CONTEXT_BUILD;
    command.template_kind = STRONGHOLD_TEMPLATE_TOWER;
    assert(stronghold_gameplay_dispatch(NULL, &command, &selection,
        &groups, &roster, 0u, 0u, 0u) == STRONGHOLD_DISPATCH_MISSING_HOST);

    puts("GAMEPLAY_DISPATCH_PASS: group-selection, build-transaction-boundary, squad-order, cancel-priority, ambiguity, fail-closed");
    return 0;
}
