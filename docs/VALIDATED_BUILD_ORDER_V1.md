# Validated Build Order Bridge V1

## Scope

This module joins three already-present diagnostic/runtime components:

1. `map_tiles.c` maps a serialized MAP tile index to the project's validated Sourcehold tile coordinates.
2. `placement_feedback.c` calls a host-supplied placement validator and fails closed unless it returns an explicit VALID result.
3. `build_order_queue.c` reserves a supplied resource-cost vector atomically when an order is enqueued.

`validated_build_order.c` is the narrow adapter between them.

## Submission sequence

- The caller supplies an order ID, blueprint ID, serialized tile index, rotation, and the same tile coordinates used by the placement query.
- The adapter verifies that the serialized tile index resolves to exactly those coordinates. A mismatch is rejected.
- The host validator is called. UNKNOWN, INVALID, missing, or unavailable validation is rejected.
- The caller must report at least 18 stable simulation frames for the same query. The caller owns the identity/reset logic for this frame counter.
- The cost lookup must return a version-verified rules-table entry for the blueprint. Missing costs fail closed.
- The existing build-order queue atomically reserves the complete cost vector. A failed enqueue leaves the queue and inventory unchanged.

## Deliberate non-claims

This is **not yet the original Stronghold building implementation**.

- No original game building-placement routine has been located or connected in the public diagnostic source tree.
- No verified original building footprint, terrain, territory, adjacency, or cost table is supplied here.
- No worker assignment, construction animation/progress, building entity creation, production logic, or save-game persistence is implemented by this adapter.
- A queued order must be revalidated against live world state when a worker starts construction and again at the actual commit boundary. This adapter does not perform that later simulation transaction.
- `economy_inventory.c` and `build_order_queue.c` are bounded C17 infrastructure abstractions. They are not evidence that the original game's economy has been reverse-engineered.

## Required next source integration

Before calling this a playable building system, locate or reverse-engineer and pin:

1. The authoritative MAP gameplay layers and their tile semantics.
2. Building blueprint/footprint definitions, rotations, terrain/territory rules and collision checks.
3. The original resource identifiers, costs, stockpile semantics and reservation/consumption timing.
4. Worker/building task dispatch and construction completion/entity registration.
5. The save/load representation for unfinished and completed buildings.

Only then implement the host callbacks using those verified routines/data. Do not infer them from the 200x200 preview or invent replacement gameplay rules.

## Host regression

`tests/test_validated_build_order.c` covers:
- 18-frame stability threshold;
- tile-index/coordinate identity;
- authoritative VALID vs INVALID result;
- cost-table absence;
- atomic reservation through the existing queue;
- duplicate order rejection without double reservation.

The Fast Track workflow compiles and executes this focused test before its broader host test stage.
