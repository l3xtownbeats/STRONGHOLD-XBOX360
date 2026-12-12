#include "unit_selection.h"

#include <assert.h>
#include <stdio.h>

static void test_roster_and_selection(void)
{
    const uint32_t ids[] = { 10u, 11u, 12u, 13u, 14u, 15u };
    const uint16_t xs[] = { 4u, 5u, 6u, 5u, 20u, 5u };
    const uint16_t ys[] = { 7u, 8u, 9u, 6u, 20u, 7u };
    const uint16_t types[] = { 2u, 2u, 3u, 2u, 2u, 2u };
    const uint8_t owners[] = { 1u, 1u, 1u, 2u, 1u, 1u };
    const uint8_t alive[] = { 1u, 1u, 1u, 1u, 0u, 1u };
    const StrongholdUnitRoster roster = {
        ids, xs, ys, types, owners, alive, 6u
    };
    uint32_t selected_ids[6] = { 0u };
    StrongholdUnitSelection selection = {
        selected_ids, 6u, 0u
    };

    assert(stronghold_unit_selection_rectangle(
        &selection, &roster, 1u, 4u, 7u, 5u, 7u));
    assert(selection.count == 2u);
    assert(selected_ids[0] == 10u && selected_ids[1] == 15u);
    assert(stronghold_unit_selection_contains(&selection, 10u));
    assert(!stronghold_unit_selection_contains(&selection, 11u));

    assert(stronghold_unit_selection_type(&selection, &roster, 1u, 10u));
    assert(selection.count == 3u);
    assert(selected_ids[0] == 10u && selected_ids[1] == 11u &&
           selected_ids[2] == 15u);

    assert(!stronghold_unit_selection_type(&selection, &roster, 2u, 10u));
    assert(selection.count == 3u);
}

static void test_control_group_round_trip(void)
{
    const uint32_t ids[] = { 1u, 2u, 3u, 4u };
    const uint16_t xs[] = { 0u, 1u, 2u, 3u };
    const uint16_t ys[] = { 0u, 1u, 2u, 3u };
    const uint16_t types[] = { 1u, 1u, 2u, 1u };
    const uint8_t owners[] = { 1u, 1u, 1u, 2u };
    const uint8_t alive[] = { 1u, 1u, 0u, 1u };
    const StrongholdUnitRoster roster = {
        ids, xs, ys, types, owners, alive, 4u
    };
    uint32_t selection_storage[4] = { 0u };
    StrongholdUnitSelection selection = { selection_storage, 4u, 0u };
    uint32_t group_storage[STRONGHOLD_CONTROL_GROUP_COUNT * 4u] = { 0u };
    StrongholdControlGroups groups = { 0 };

    assert(stronghold_control_groups_init(&groups, group_storage,
        sizeof(group_storage) / sizeof(group_storage[0]), 4u));
    assert(stronghold_unit_selection_rectangle(
        &selection, &roster, 1u, 0u, 0u, 3u, 3u));
    assert(selection.count == 2u);
    assert(stronghold_unit_selection_assign_group(&selection, &groups, 2u));

    stronghold_unit_selection_clear(&selection);
    assert(selection.count == 0u);
    assert(stronghold_unit_selection_select_group(
        &selection, &groups, &roster, 2u, 1u));
    assert(selection.count == 2u);
    assert(selection_storage[0] == 1u && selection_storage[1] == 2u);

    /* A group with stale/dead/foreign IDs is filtered to live owner units. */
    const uint32_t mixed[] = { 1u, 3u, 4u, 999u };
    assert(stronghold_control_groups_assign(&groups, 1u, mixed, 4u));
    assert(stronghold_unit_selection_select_group(
        &selection, &groups, &roster, 1u, 1u));
    assert(selection.count == 1u && selection_storage[0] == 1u);
}

static void test_capacity_failure_is_atomic(void)
{
    const uint32_t ids[] = { 1u, 2u, 3u };
    const uint16_t xs[] = { 1u, 2u, 3u };
    const uint16_t ys[] = { 1u, 2u, 3u };
    const uint16_t types[] = { 1u, 1u, 1u };
    const uint8_t owners[] = { 1u, 1u, 1u };
    const uint8_t alive[] = { 1u, 1u, 1u };
    const StrongholdUnitRoster roster = {
        ids, xs, ys, types, owners, alive, 3u
    };
    uint32_t storage[1] = { 77u };
    StrongholdUnitSelection selection = { storage, 1u, 1u };
    assert(!stronghold_unit_selection_rectangle(
        &selection, &roster, 1u, 0u, 0u, 4u, 4u));
    assert(selection.count == 1u && storage[0] == 77u);
}

int main(void)
{
    test_roster_and_selection();
    test_control_group_round_trip();
    test_capacity_failure_is_atomic();
    puts("PASS: rectangle/type selection, owner/liveness filtering and control groups");
    return 0;
}
