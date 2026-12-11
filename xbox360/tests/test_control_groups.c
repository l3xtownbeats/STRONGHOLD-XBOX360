#include "control_groups.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    uint32_t storage[STRONGHOLD_CONTROL_GROUP_COUNT * 4u];
    StrongholdControlGroups groups = {0};
    assert(STRONGHOLD_CONTROL_GROUP_COUNT == 10);
    assert(stronghold_control_groups_init(
        &groups, storage, sizeof(storage) / sizeof(storage[0]), 4u));

    const uint32_t first_selection[] = { 101u, 205u, 309u };
    assert(stronghold_control_groups_assign(&groups, 0u, first_selection, 3u));
    const uint32_t *view = NULL;
    size_t count = 0u;
    assert(stronghold_control_groups_get(&groups, 0u, &view, &count));
    assert(count == 3u && view[0] == 101u && view[1] == 205u && view[2] == 309u);

    uint32_t mutable_selection[] = { 700u, 701u };
    assert(stronghold_control_groups_assign(&groups, 1u, mutable_selection, 2u));
    mutable_selection[0] = 999u;
    assert(stronghold_control_groups_get(&groups, 1u, &view, &count));
    assert(count == 2u && view[0] == 700u && view[1] == 701u);

    assert(stronghold_control_groups_get(&groups, 0u, &view, &count));
    assert(stronghold_control_groups_assign(&groups, 2u, view, count));
    assert(stronghold_control_groups_get(&groups, 2u, &view, &count));
    assert(count == 3u && view[0] == 101u && view[2] == 309u);

    const uint32_t duplicate_ids[] = { 11u, 11u };
    assert(!stronghold_control_groups_assign(&groups, 0u, duplicate_ids, 2u));
    assert(stronghold_control_groups_get(&groups, 0u, &view, &count));
    assert(count == 3u && view[0] == 101u && view[2] == 309u);

    const uint32_t too_many[] = { 1u, 2u, 3u, 4u, 5u };
    assert(!stronghold_control_groups_assign(&groups, 0u, too_many, 5u));
    assert(!stronghold_control_groups_assign(&groups, 10u, first_selection, 3u));
    assert(!stronghold_control_groups_assign(&groups, 0u, NULL, 1u));

    /* First and last slots are independently addressable. */
    assert(stronghold_control_groups_assign(&groups, 9u, first_selection, 3u));
    assert(stronghold_control_groups_get(&groups, 9u, &view, &count));
    assert(count == 3u && view[0] == 101u && view[2] == 309u);

    assert(stronghold_control_groups_get(&groups, 1u, &view, &count));
    assert(count == 2u && view[0] == 700u);
    assert(!stronghold_control_groups_get(&groups, 3u, &view, &count));
    assert(view == NULL && count == 0u);

    assert(stronghold_control_groups_clear(&groups, 1u));
    assert(!stronghold_control_groups_get(&groups, 1u, &view, &count));
    assert(stronghold_control_groups_get(&groups, 0u, &view, &count));
    assert(count == 3u && view[0] == 101u);

    assert(!stronghold_control_groups_init(&groups, storage, 39u, 4u));
    assert(groups.storage == NULL);
    assert(!stronghold_control_groups_init(&groups, storage, 800u, 201u));

    puts("CONTROL_GROUPS_PASS slots=10 capacity=4 alias=PASS transactional=PASS");
    return 0;
}
