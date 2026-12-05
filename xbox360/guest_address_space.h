#ifndef STRONGHOLD_GUEST_ADDRESS_SPACE_H
#define STRONGHOLD_GUEST_ADDRESS_SPACE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_GUEST_ADDRESS_SPACE_MAX_REGIONS = 16u,
    STRONGHOLD_HD_PREFERRED_IMAGE_BASE = 0x00400000u,
    STRONGHOLD_HD_SIZE_OF_IMAGE = 0x012AB000u
};

typedef enum {
    STRONGHOLD_GUEST_REGION_NONE = 0,
    STRONGHOLD_GUEST_REGION_HD_IMAGE = 1,
    STRONGHOLD_GUEST_REGION_STACK = 2,
    STRONGHOLD_GUEST_REGION_HEAP = 3,
    STRONGHOLD_GUEST_REGION_IMPORT_STUBS = 4,
    STRONGHOLD_GUEST_REGION_RUNTIME = 5,
    STRONGHOLD_GUEST_REGION_MODULE = 6
} StrongholdGuestRegionKind;

typedef struct {
    uint32_t start;
    uint64_t end_exclusive;
    StrongholdGuestRegionKind kind;
} StrongholdGuestAddressRegion;

typedef struct {
    StrongholdGuestAddressRegion regions[STRONGHOLD_GUEST_ADDRESS_SPACE_MAX_REGIONS];
    size_t count;
} StrongholdGuestAddressSpace;

void stronghold_guest_address_space_init(StrongholdGuestAddressSpace *space);

/* Reserve a half-open [start, start + size) guest VA interval. The end may be
 * exactly 2^32, but may never exceed it. Overlap and zero-sized ranges fail. */
bool stronghold_guest_address_space_reserve(
    StrongholdGuestAddressSpace *space, uint32_t start, uint64_t size,
    StrongholdGuestRegionKind kind);

/* Release an exact reservation. Start and kind must match; size is checked
 * against the stored end to prevent accidental removal of an adjacent region. */
bool stronghold_guest_address_space_release(
    StrongholdGuestAddressSpace *space, uint32_t start, uint64_t size,
    StrongholdGuestRegionKind kind);

/* Reserve the verified, relocation-stripped Stronghold HD PE32 image range.
 * This exact range belongs to the audited 2,787,616-byte executable whose
 * SHA-256 is 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0. */
bool stronghold_guest_address_space_reserve_hd_image(
    StrongholdGuestAddressSpace *space);

/* Query whether any registered interval intersects [start, start + size). */
bool stronghold_guest_address_space_overlaps(
    const StrongholdGuestAddressSpace *space, uint32_t start, uint64_t size);

#endif
