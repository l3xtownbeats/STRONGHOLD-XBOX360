#include "map_cursor.h"
#include "map_projection.h"
#include "map_tiles.h"
#include "world_placement.h"

#include <assert.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    uint32_t validate_calls;
    uint32_t commit_calls;
    bool valid;
    bool commit_ok;
    uint16_t reason;
    StrongholdPlacementCandidate last_committed;
} FakeEngine;

static StrongholdEnginePlacementResult fake_validate(
    void *context, const StrongholdPlacementCandidate *candidate)
{
    FakeEngine *engine = (FakeEngine *)context;
    assert(engine != NULL && candidate != NULL);
    ++engine->validate_calls;
    return (StrongholdEnginePlacementResult){
        engine->valid ? STRONGHOLD_ENGINE_PLACEMENT_VALID
                      : STRONGHOLD_ENGINE_PLACEMENT_BLOCKED,
        engine->reason
    };
}

static bool fake_commit(
    void *context, const StrongholdPlacementCandidate *candidate,
    uint16_t *failure_reason_id)
{
    FakeEngine *engine = (FakeEngine *)context;
    assert(engine != NULL && candidate != NULL);
    ++engine->commit_calls;
    engine->last_committed = *candidate;
    if (failure_reason_id != NULL)
        *failure_reason_id = engine->reason;
    return engine->commit_ok;
}

static void test_tile_index_roundtrip(void)
{
    for (uint32_t original = 0u;
         original < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++original) {
        StrongholdMapTilePosition position;
        uint32_t recovered = UINT32_MAX;
        assert(stronghold_map_tile_position(original, &position));
        assert(stronghold_map_tile_index(position.tile_x, position.tile_y, &recovered));
        assert(recovered == original);
    }
    uint32_t index = 123u;
    assert(!stronghold_map_tile_index(0u, 0u, &index) && index == 0u);
    assert(!stronghold_map_tile_index(400u, 200u, &index));
    assert(!stronghold_map_tile_index(200u, 400u, &index));
}

static void test_map_cursor_centres_and_offsets(void)
{
    const uint16_t half_width = 16u, half_height = 8u;
    const int32_t origin_x = 640, origin_y = 360;
    static const int32_t offsets[4][2] = {
        { 4, 0 }, { -4, 0 }, { 0, 2 }, { 0, -2 }
    };
    for (uint32_t original = 0u;
         original < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++original) {
        StrongholdMapTilePosition expected, picked;
        StrongholdMapPixel centre;
        uint32_t picked_index = UINT32_MAX;
        assert(stronghold_map_tile_position(original, &expected));
        assert(stronghold_map_project_tile(
            expected.tile_x, expected.tile_y, half_width, half_height,
            origin_x, origin_y, &centre));
        assert(stronghold_map_pick_tile(
            centre.x, centre.y, half_width, half_height,
            origin_x, origin_y, &picked_index, &picked));
        assert(picked_index == original);
        for (size_t i = 0u; i < 4u; ++i) {
            assert(stronghold_map_pick_tile(
                centre.x + offsets[i][0], centre.y + offsets[i][1],
                half_width, half_height, origin_x, origin_y,
                &picked_index, &picked));
            assert(picked_index == original);
        }
    }
    uint32_t index = 1u;
    StrongholdMapTilePosition position;
    assert(!stronghold_map_pick_tile(
        0, 0, half_width, half_height, origin_x, origin_y, &index, &position));
    assert(index == 0u);
    assert(!stronghold_map_pick_tile(
        origin_x, origin_y, 0u, half_height, origin_x, origin_y, &index, &position));
    assert(!stronghold_map_pick_tile(
        INT32_MAX, INT32_MIN, half_width, half_height,
        origin_x, origin_y, &index, &position));
}

static StrongholdPlacementOps make_ops(FakeEngine *engine)
{
    return (StrongholdPlacementOps){ engine, fake_validate, fake_commit };
}

static StrongholdPlacementCandidate make_candidate(void)
{
    return (StrongholdPlacementCandidate){ 17u, 40123u, 7u, 0u };
}

static void feed_valid_frames(
    StrongholdPlacementGate *gate,
    const StrongholdPlacementCandidate *candidate,
    const StrongholdPlacementOps *ops,
    uint64_t first_frame)
{
    for (uint16_t i = 0u; i < STRONGHOLD_PLACEMENT_READY_FRAMES; ++i) {
        const StrongholdPlacementPreview preview =
            stronghold_placement_update(gate, first_frame + i, candidate, ops);
        assert(preview.stable_frames == (uint16_t)(i + 1u));
        assert(preview.state == (i + 1u == STRONGHOLD_PLACEMENT_READY_FRAMES
            ? STRONGHOLD_PREVIEW_READY : STRONGHOLD_PREVIEW_WAITING));
    }
}

static void test_18_frame_gate_and_commit(void)
{
    StrongholdPlacementGate gate = {0};
    FakeEngine engine = {0u, 0u, true, true, 0u, {0}};
    const StrongholdPlacementOps ops = make_ops(&engine);
    const StrongholdPlacementCandidate candidate = make_candidate();
    feed_valid_frames(&gate, &candidate, &ops, 100u);
    assert(engine.validate_calls == STRONGHOLD_PLACEMENT_READY_FRAMES);
    uint16_t reason = 999u;
    assert(stronghold_placement_try_commit(&gate, 117u, &candidate, &ops, &reason)
        == STRONGHOLD_COMMIT_SUCCEEDED);
    assert(engine.validate_calls == STRONGHOLD_PLACEMENT_READY_FRAMES + 1u);
    assert(engine.commit_calls == 1u && reason == 0u);
    assert(engine.last_committed.serialized_tile == candidate.serialized_tile);
    assert(stronghold_placement_try_commit(&gate, 117u, &candidate, &ops, &reason)
        == STRONGHOLD_COMMIT_NOT_READY);
}

static void test_candidate_revision_frame_and_validation_resets(void)
{
    StrongholdPlacementGate gate = {0};
    FakeEngine engine = {0u, 0u, true, true, 0u, {0}};
    const StrongholdPlacementOps ops = make_ops(&engine);
    StrongholdPlacementCandidate candidate = make_candidate();
    (void)stronghold_placement_update(&gate, 1u, &candidate, &ops);
    (void)stronghold_placement_update(&gate, 2u, &candidate, &ops);
    StrongholdPlacementPreview preview =
        stronghold_placement_update(&gate, 2u, &candidate, &ops);
    assert(preview.state == STRONGHOLD_PREVIEW_WAITING && preview.stable_frames == 1u);
    preview = stronghold_placement_update(&gate, 3u, &candidate, &ops);
    assert(preview.stable_frames == 2u);
    candidate.rotation = 1u;
    preview = stronghold_placement_update(&gate, 4u, &candidate, &ops);
    assert(preview.stable_frames == 1u);
    ++candidate.world_revision;
    preview = stronghold_placement_update(&gate, 5u, &candidate, &ops);
    assert(preview.stable_frames == 1u);
    preview = stronghold_placement_update(&gate, 7u, &candidate, &ops);
    assert(preview.stable_frames == 1u);
    engine.valid = false;
    engine.reason = 42u;
    preview = stronghold_placement_update(&gate, 8u, &candidate, &ops);
    assert(preview.state == STRONGHOLD_PREVIEW_BLOCKED);
    assert(preview.reason_id == 42u && preview.stable_frames == 0u);
    engine.valid = true;
    preview = stronghold_placement_update(&gate, 9u, &candidate, &ops);
    assert(preview.stable_frames == 1u);
}

static void test_commit_candidate_mismatch_clears_ready_state(void)
{
    StrongholdPlacementGate gate = {0};
    FakeEngine engine = {0u, 0u, true, true, 0u, {0}};
    const StrongholdPlacementOps ops = make_ops(&engine);
    StrongholdPlacementCandidate candidate = make_candidate();
    feed_valid_frames(&gate, &candidate, &ops, 200u);

    StrongholdPlacementCandidate changed = candidate;
    ++changed.serialized_tile;
    uint16_t reason = 0u;
    assert(stronghold_placement_try_commit(
        &gate, 217u, &changed, &ops, &reason) == STRONGHOLD_COMMIT_NOT_READY);
    assert(!gate.has_candidate && gate.stable_frames == 0u);
    assert(engine.commit_calls == 0u);

    /* The prior candidate cannot reuse the stale READY state on the same frame. */
    assert(stronghold_placement_try_commit(
        &gate, 217u, &candidate, &ops, &reason) == STRONGHOLD_COMMIT_NOT_READY);
    assert(engine.commit_calls == 0u);
}

static void test_fail_closed_and_fresh_commit_validation(void)
{
    StrongholdPlacementGate gate = {0};
    FakeEngine engine = {0u, 0u, true, true, 0u, {0}};
    const StrongholdPlacementOps ops = make_ops(&engine);
    StrongholdPlacementCandidate candidate = make_candidate();
    StrongholdPlacementPreview preview =
        stronghold_placement_update(&gate, 1u, &candidate, NULL);
    assert(preview.state == STRONGHOLD_PREVIEW_ENGINE_UNAVAILABLE);
    candidate.blueprint_id = 0u;
    preview = stronghold_placement_update(&gate, 2u, &candidate, &ops);
    assert(preview.state == STRONGHOLD_PREVIEW_BLOCKED);
    candidate = make_candidate();
    feed_valid_frames(&gate, &candidate, &ops, 10u);
    engine.valid = false;
    engine.reason = 77u;
    uint16_t reason = 0u;
    assert(stronghold_placement_try_commit(&gate, 27u, &candidate, &ops, &reason)
        == STRONGHOLD_COMMIT_REVALIDATION_BLOCKED);
    assert(reason == 77u && engine.commit_calls == 0u);
    engine.valid = true;
    feed_valid_frames(&gate, &candidate, &ops, 40u);
    engine.commit_ok = false;
    engine.reason = 88u;
    assert(stronghold_placement_try_commit(&gate, 57u, &candidate, &ops, &reason)
        == STRONGHOLD_COMMIT_REJECTED);
    assert(reason == 88u && engine.commit_calls == 1u);
    feed_valid_frames(&gate, &candidate, &ops, 80u);
    StrongholdPlacementOps no_commit = ops;
    no_commit.commit = NULL;
    assert(stronghold_placement_try_commit(&gate, 97u, &candidate, &no_commit, &reason)
        == STRONGHOLD_COMMIT_ENGINE_UNAVAILABLE);
}

int main(void)
{
    test_tile_index_roundtrip();
    test_map_cursor_centres_and_offsets();
    test_18_frame_gate_and_commit();
    test_candidate_revision_frame_and_validation_resets();
    test_commit_candidate_mismatch_clears_ready_state();
    test_fail_closed_and_fresh_commit_validation();
    puts("world placement: 6 test groups PASS; 80,400 tile round-trips PASS");
    return 0;
}
