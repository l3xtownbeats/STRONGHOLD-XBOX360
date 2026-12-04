#include "resource_budget.h"

#include <assert.h>
#include <stdint.h>

int main(void)
{
    StrongholdTextureBudget budget = {0};
    uint32_t allocation_bytes = 0u;

    assert(!stronghold_texture_allocation_bytes(1u, 0));
    assert(!stronghold_texture_allocation_bytes(0u, &allocation_bytes));
    assert(!stronghold_texture_allocation_bytes(UINT32_MAX, &allocation_bytes));
    assert(stronghold_texture_allocation_bytes(1u, &allocation_bytes));
    assert(allocation_bytes == 64u * 1024u);
    assert(stronghold_texture_allocation_bytes(64u * 1024u, &allocation_bytes));
    assert(allocation_bytes == 64u * 1024u);
    assert(stronghold_texture_allocation_bytes(64u * 1024u + 1u, &allocation_bytes));
    assert(allocation_bytes == 128u * 1024u);
    assert(stronghold_texture_allocation_bytes(
        STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES, &allocation_bytes));
    assert(allocation_bytes == STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES);
    assert(!stronghold_texture_allocation_bytes(
        UINT32_MAX - 64u * 1024u + 2u, &allocation_bytes));

    assert(!stronghold_texture_budget_reserve(0, 1u));
    assert(!stronghold_texture_budget_reserve(&budget, 0u));
    assert(budget.used_bytes == 0u && budget.peak_bytes == 0u);

    assert(stronghold_texture_budget_reserve(
        &budget, 32u * 1024u * 1024u));
    assert(stronghold_texture_budget_reserve(
        &budget, 48u * 1024u * 1024u));
    assert(budget.used_bytes == 80u * 1024u * 1024u);
    assert(budget.peak_bytes == budget.used_bytes);

    assert(!stronghold_texture_budget_reserve(
        &budget, 16u * 1024u * 1024u + 1u));
    assert(!stronghold_texture_budget_reserve(&budget, UINT32_MAX));
    assert(budget.used_bytes == 80u * 1024u * 1024u);

    assert(stronghold_texture_budget_release(
        &budget, 48u * 1024u * 1024u));
    assert(budget.used_bytes == 32u * 1024u * 1024u);
    assert(!stronghold_texture_budget_release(&budget, UINT32_MAX));
    assert(!stronghold_texture_budget_release(&budget, 0u));
    assert(stronghold_texture_budget_reserve(
        &budget, 64u * 1024u * 1024u));
    assert(budget.used_bytes == STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES);
    assert(budget.peak_bytes == STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES);
    assert(!stronghold_texture_budget_reserve(&budget, 1u));
    assert(stronghold_texture_budget_release(
        &budget, STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES));
    assert(budget.used_bytes == 0u);
    assert(budget.peak_bytes == STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES);
    return 0;
}
