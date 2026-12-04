#ifndef STRONGHOLD_RESOURCE_BUDGET_H
#define STRONGHOLD_RESOURCE_BUDGET_H

#include <stdbool.h>
#include <stdint.h>

enum {
    STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES = 96u * 1024u * 1024u
};

typedef struct {
    uint32_t used_bytes;
    uint32_t peak_bytes;
} StrongholdTextureBudget;

/* Reserve/release Xenos allocation size_bytes, including hardware tiling padding. */
bool stronghold_texture_budget_reserve(StrongholdTextureBudget *budget, uint32_t size_bytes);
bool stronghold_texture_budget_release(StrongholdTextureBudget *budget, uint32_t size_bytes);

#endif
