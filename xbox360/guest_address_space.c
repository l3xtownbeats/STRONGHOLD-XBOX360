#include "guest_address_space.h"

#include <string.h>

static bool valid_range(uint32_t start, uint64_t size, uint64_t *end_out)
{
    const uint64_t end = (uint64_t)start + size;
    if (size == 0u || end > UINT64_C(0x100000000))
        return false;
    if (end_out != NULL)
        *end_out = end;
    return true;
}

void stronghold_guest_address_space_init(StrongholdGuestAddressSpace *space)
{
    if (space != NULL)
        memset(space, 0, sizeof(*space));
}

bool stronghold_guest_address_space_overlaps(
    const StrongholdGuestAddressSpace *space, uint32_t start, uint64_t size)
{
    uint64_t end;
    if (space == NULL || space->count > STRONGHOLD_GUEST_ADDRESS_SPACE_MAX_REGIONS ||
        !valid_range(start, size, &end))
        return true;
    for (size_t i = 0u; i < space->count; ++i) {
        const StrongholdGuestAddressRegion *const region = &space->regions[i];
        if ((uint64_t)start < region->end_exclusive &&
            (uint64_t)region->start < end)
            return true;
    }
    return false;
}

bool stronghold_guest_address_space_reserve(
    StrongholdGuestAddressSpace *space, uint32_t start, uint64_t size,
    StrongholdGuestRegionKind kind)
{
    uint64_t end;
    if (space == NULL ||
        space->count > STRONGHOLD_GUEST_ADDRESS_SPACE_MAX_REGIONS ||
        kind == STRONGHOLD_GUEST_REGION_NONE ||
        (unsigned)kind > (unsigned)STRONGHOLD_GUEST_REGION_MODULE ||
        space->count >= STRONGHOLD_GUEST_ADDRESS_SPACE_MAX_REGIONS ||
        !valid_range(start, size, &end) ||
        stronghold_guest_address_space_overlaps(space, start, size))
        return false;

    size_t insert_at = 0u;
    while (insert_at < space->count &&
           space->regions[insert_at].start < start)
        ++insert_at;

    for (size_t i = space->count; i > insert_at; --i)
        space->regions[i] = space->regions[i - 1u];

    space->regions[insert_at].start = start;
    space->regions[insert_at].end_exclusive = end;
    space->regions[insert_at].kind = kind;
    ++space->count;
    return true;
}

bool stronghold_guest_address_space_release(
    StrongholdGuestAddressSpace *space, uint32_t start, uint64_t size,
    StrongholdGuestRegionKind kind)
{
    uint64_t end = 0u;
    if (space == NULL ||
        space->count > STRONGHOLD_GUEST_ADDRESS_SPACE_MAX_REGIONS ||
        kind == STRONGHOLD_GUEST_REGION_NONE ||
        (unsigned)kind > (unsigned)STRONGHOLD_GUEST_REGION_MODULE ||
        !valid_range(start, size, &end))
        return false;

    for (size_t i = 0u; i < space->count; ++i) {
        StrongholdGuestAddressRegion *const region = &space->regions[i];
        if (region->start != start || region->end_exclusive != end ||
            region->kind != kind)
            continue;
        for (size_t j = i + 1u; j < space->count; ++j)
            space->regions[j - 1u] = space->regions[j];
        --space->count;
        memset(&space->regions[space->count], 0,
               sizeof(space->regions[space->count]));
        return true;
    }
    return false;
}

bool stronghold_guest_address_space_reserve_hd_image(
    StrongholdGuestAddressSpace *space)
{
    return stronghold_guest_address_space_reserve(
        space, STRONGHOLD_HD_PREFERRED_IMAGE_BASE,
        STRONGHOLD_HD_SIZE_OF_IMAGE, STRONGHOLD_GUEST_REGION_HD_IMAGE);
}
