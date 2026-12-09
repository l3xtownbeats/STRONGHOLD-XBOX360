#include "placement_feedback.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    StrongholdPlacementQuery seen;
    StrongholdPlacementResult response;
    bool available;
    unsigned calls;
} FakeValidator;

static bool fake_validate(
    void *context,
    const StrongholdPlacementQuery *query,
    StrongholdPlacementResult *result)
{
    FakeValidator *fake = (FakeValidator *)context;
    fake->seen = *query;
    fake->calls++;
    if (!fake->available)
        return false;
    *result = fake->response;
    return true;
}

int main(void)
{
    FakeValidator fake;
    memset(&fake, 0, sizeof(fake));
    fake.available = true;
    fake.response.status = STRONGHOLD_PLACEMENT_VALID;
    fake.response.reason = STRONGHOLD_PLACEMENT_REASON_NONE;

    const StrongholdPlacementQuery query = { 17u, 21u, 34u, 2u };
    StrongholdPlacementResult result =
        stronghold_placement_validate(fake_validate, &fake, &query);
    assert(result.status == STRONGHOLD_PLACEMENT_VALID);
    assert(fake.calls == 1u);
    assert(fake.seen.blueprint_id == 17u);
    assert(fake.seen.tile_x == 21u && fake.seen.tile_y == 34u);
    assert(fake.seen.rotation == 2u);

    StrongholdPlacementHint hint;
    stronghold_placement_hint_update(&result, 17u, true, &hint);
    assert(hint.kind == STRONGHOLD_HINT_VALID);
    assert(!hint.confirm_enabled);
    stronghold_placement_hint_update(&result, 18u, true, &hint);
    assert(hint.confirm_enabled);

    StrongholdPlacementStability stability = {0};
    assert(stronghold_placement_stability_update(
        &stability, &query, &result) == 1u);
    for (unsigned frame = 2u; frame <= 18u; ++frame)
        assert(stronghold_placement_stability_update(
            &stability, &query, &result) == frame);
    stronghold_placement_hint_update(
        &result, stability.stable_frames, true, &hint);
    assert(hint.confirm_enabled);

    StrongholdPlacementQuery changed = query;
    changed.tile_x++;
    assert(stronghold_placement_stability_update(
        &stability, &changed, &result) == 1u);
    changed = query;
    changed.rotation++;
    assert(stronghold_placement_stability_update(
        &stability, &changed, &result) == 1u);
    changed = query;
    changed.blueprint_id++;
    assert(stronghold_placement_stability_update(
        &stability, &changed, &result) == 1u);

    fake.response.status = STRONGHOLD_PLACEMENT_INVALID;
    fake.response.reason = STRONGHOLD_PLACEMENT_REASON_WATER;
    result = stronghold_placement_validate(fake_validate, &fake, &query);
    assert(stronghold_placement_stability_update(
        &stability, &query, &result) == 0u);
    stronghold_placement_hint_update(&result, 99u, true, &hint);
    assert(hint.kind == STRONGHOLD_HINT_INVALID);
    assert(!hint.confirm_enabled);
    assert(strcmp(stronghold_placement_reason_token(hint.reason),
                  "placement.water") == 0);

    fake.available = false;
    result = stronghold_placement_validate(fake_validate, &fake, &query);
    assert(result.status == STRONGHOLD_PLACEMENT_UNKNOWN);
    assert(stronghold_placement_stability_update(
        &stability, &query, &result) == 0u);
    stronghold_placement_hint_update(&result, 99u, true, &hint);
    assert(hint.kind == STRONGHOLD_HINT_UNKNOWN);
    assert(!hint.confirm_enabled);

    result = stronghold_placement_validate(NULL, &fake, &query);
    assert(result.status == STRONGHOLD_PLACEMENT_UNKNOWN);

    result.status = (StrongholdPlacementStatus)99;
    result.reason = STRONGHOLD_PLACEMENT_REASON_NONE;
    assert(stronghold_placement_stability_update(
        &stability, &query, &result) == 0u);
    stronghold_placement_hint_update(&result, 99u, true, &hint);
    assert(hint.kind == STRONGHOLD_HINT_UNKNOWN);
    assert(!hint.confirm_enabled);
    stronghold_placement_hint_update(&result, 99u, false, &hint);
    assert(hint.kind == STRONGHOLD_HINT_NEUTRAL);
    assert(!hint.confirm_enabled);

    puts("placement feedback tests: PASS (query identity, consecutive frames, fail-closed reset)");
    return 0;
}
