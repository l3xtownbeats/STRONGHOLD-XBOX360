#include "resource_budget.h"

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
