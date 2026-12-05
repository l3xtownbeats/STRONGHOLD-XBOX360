#include "guest_address_space.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    StrongholdGuestAddressSpace space;
    stronghold_guest_address_space_init(&space);
    assert(space.count == 0u);

    /* Exact, relocation-stripped HD image range from the audited PE32. */
    assert(stronghold_guest_address_space_reserve_hd_image(&space));
    assert(space.count == 1u);
    assert(space.regions[0].start == UINT32_C(0x00400000));
    assert(space.regions[0].end_exclusive == UINT64_C(0x016AB000));
    assert(space.regions[0].kind == STRONGHOLD_GUEST_REGION_HD_IMAGE);

    /* A collision with the fixed image must fail without mutating the plan. */
    assert(!stronghold_guest_address_space_reserve(
        &space, UINT32_C(0x01000000), UINT64_C(0x10000),
        STRONGHOLD_GUEST_REGION_STACK));
    assert(space.count == 1u);

    /* Half-open adjacency is valid; the allocator keeps regions sorted. */
    assert(stronghold_guest_address_space_reserve(
        &space, UINT32_C(0x016AB000), UINT64_C(0x20000),
        STRONGHOLD_GUEST_REGION_STACK));
    assert(stronghold_guest_address_space_reserve(
        &space, UINT32_C(0x00300000), UINT64_C(0x10000),
        STRONGHOLD_GUEST_REGION_RUNTIME));
    assert(space.count == 3u);
    assert(space.regions[0].start == UINT32_C(0x00300000));
    assert(space.regions[1].start == UINT32_C(0x00400000));
    assert(space.regions[2].start == UINT32_C(0x016AB000));

    assert(stronghold_guest_address_space_overlaps(
        &space, UINT32_C(0x00400000), 1u));
    assert(stronghold_guest_address_space_overlaps(
        &space, UINT32_C(0x016AAFFF), 1u)); /* final image byte */
    assert(!stronghold_guest_address_space_overlaps(
        &space, UINT32_C(0x016CB000), UINT64_C(0x1000)));

    /* Invalid/overflowing ranges are rejected, including end > 2^32. */
    assert(!stronghold_guest_address_space_reserve(
        &space, UINT32_C(0x02000000), 0u, STRONGHOLD_GUEST_REGION_HEAP));
    assert(!stronghold_guest_address_space_reserve(
        &space, UINT32_C(0xFFFFFFF0), UINT64_C(0x20),
        STRONGHOLD_GUEST_REGION_HEAP));
    assert(stronghold_guest_address_space_overlaps(
        &space, UINT32_C(0xFFFFFFF0), UINT64_C(0x20)));

    /* Exact release supports rollback without disturbing adjacent reservations. */
    assert(!stronghold_guest_address_space_release(
        &space, UINT32_C(0x00400000), STRONGHOLD_HD_SIZE_OF_IMAGE,
        STRONGHOLD_GUEST_REGION_STACK));
    assert(stronghold_guest_address_space_release(
        &space, UINT32_C(0x00400000), STRONGHOLD_HD_SIZE_OF_IMAGE,
        STRONGHOLD_GUEST_REGION_HD_IMAGE));
    assert(space.count == 2u);
    assert(space.regions[0].start == UINT32_C(0x00300000));
    assert(space.regions[1].start == UINT32_C(0x016AB000));
    assert(!stronghold_guest_address_space_overlaps(
        &space, UINT32_C(0x00400000), STRONGHOLD_HD_SIZE_OF_IMAGE));

    /* Corrupt counts fail closed instead of indexing beyond the fixed array. */
    {
        StrongholdGuestAddressSpace invalid = space;
        invalid.count = STRONGHOLD_GUEST_ADDRESS_SPACE_MAX_REGIONS + 1u;
        assert(stronghold_guest_address_space_overlaps(&invalid, 0u, 1u));
        assert(!stronghold_guest_address_space_reserve(
            &invalid, UINT32_C(0x03000000), 0x1000u,
            STRONGHOLD_GUEST_REGION_HEAP));
        assert(!stronghold_guest_address_space_release(
            &invalid, UINT32_C(0x00300000), 0x10000u,
            STRONGHOLD_GUEST_REGION_RUNTIME));
    }

    /* A range ending exactly at 2^32 is representable and valid. */
    assert(stronghold_guest_address_space_reserve(
        &space, UINT32_C(0xFFFFF000), UINT64_C(0x1000),
        STRONGHOLD_GUEST_REGION_MODULE));
    assert(space.regions[space.count - 1u].end_exclusive ==
           UINT64_C(0x100000000));

    puts("guest_address_space: PASS");
    return 0;
}
