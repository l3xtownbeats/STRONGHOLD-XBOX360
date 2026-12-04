#ifndef STRONGHOLD_RESOURCE_BUDGET_H
#define STRONGHOLD_RESOURCE_BUDGET_H

#include <stdbool.h>
#include <stdint.h>

enum {
    STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES = 96u * 1024u * 1024u,
    STRONGHOLD_XENOS_ALLOCATION_GRANULARITY_BYTES = 64u * 1024u
};

typedef struct {
    uint32_t used_bytes;
    uint32_t peak_bytes;
} StrongholdTextureBudget;

/* Round texture layout bytes to the XSDK GPU allocator's 64 KiB large pages. */
bool stronghold_texture_allocation_bytes(uint32_t texture_bytes, uint32_t *allocation_bytes);

/* Reserve/release the page-rounded Xenos GPU allocation footprint. */
bool stronghold_texture_budget_reserve(StrongholdTextureBudget *budget, uint32_t size_bytes);
bool stronghold_texture_budget_release(StrongholdTextureBudget *budget, uint32_t size_bytes);

#endif
