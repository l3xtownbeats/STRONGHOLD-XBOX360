#include "resource_budget.h"

#include <limits.h>

bool stronghold_texture_allocation_bytes(uint32_t texture_bytes, uint32_t *allocation_bytes)
{
    const uint32_t granularity = STRONGHOLD_XENOS_ALLOCATION_GRANULARITY_BYTES;
    if (allocation_bytes == 0 || texture_bytes == 0u ||
        texture_bytes > UINT32_MAX - (granularity - 1u))
        return false;

    *allocation_bytes = (texture_bytes + granularity - 1u) & ~(granularity - 1u);
    return *allocation_bytes != 0u;
}

bool stronghold_texture_budget_reserve(StrongholdTextureBudget *budget, uint32_t size_bytes)
{
    if (budget == 0 || size_bytes == 0u ||
        budget->used_bytes > STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES ||
        size_bytes > STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES - budget->used_bytes)
        return false;

    budget->used_bytes += size_bytes;
    if (budget->used_bytes > budget->peak_bytes)
        budget->peak_bytes = budget->used_bytes;
    return true;
}

bool stronghold_texture_budget_release(StrongholdTextureBudget *budget, uint32_t size_bytes)
{
    if (budget == 0 || size_bytes == 0u || size_bytes > budget->used_bytes)
        return false;
    budget->used_bytes -= size_bytes;
    return true;
}
