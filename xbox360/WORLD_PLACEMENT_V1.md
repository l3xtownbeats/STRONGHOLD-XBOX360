# Native World Placement V1 (C17)

This slice adds deterministic cursor picking and a fail-closed placement readiness gate to the existing C17 Xbox 360 port. It does not introduce a second engine and does not replace Stronghold's placement, construction, economy, or pathfinding rules.

## Files

- `map_tiles.h/.c`: exact inverse from `(tile_x, tile_y)` to the existing serialized MAP index.
- `map_cursor.h/.c`: integer-only inverse of `stronghold_map_project_tile()` for screen-space cursor picking.
- `world_placement.h/.c`: frame-stable placement preview, engine revalidation, and a callback to the owning placement transaction.
- `tests/test_world_placement.c`: exhaustive coordinate round-trip and placement-gate regression tests.

## Coordinate contract

The existing map projection is:

```
screen_x = origin_x + (tile_x - tile_y) * half_tile_width
screen_y = origin_y + (tile_x + tile_y) * half_tile_height
```

`stronghold_map_pick_tile()` inverts this transform with 64-bit integer arithmetic and nearest-integer rounding. Its `map_origin_screen_x/y` arguments must already include the current camera translation. The resulting coordinate is checked against the serialized 80,400-tile diamond domain and converted to the exact MAP index.

At an exact tile boundary, more than one tile can be a valid geometric interpretation. The implementation uses deterministic round-half-away-from-zero; callers should use the rendered cursor position and the same camera origin as the renderer.

## Placement contract

`StrongholdPlacementCandidate` identifies the selected blueprint, serialized MAP tile, rotation, and caller-maintained world revision. The engine adapter must do the actual full-footprint test; it must not reduce this to a single-tile heuristic.

- `validate()` must call the owning game's placement validator and return a reason ID suitable for the UI/localization layer.
- The candidate must remain valid and unchanged for 18 consecutive simulation frames.
- A duplicate, out-of-order, or skipped frame restarts the stable interval.
- A blueprint/tile/rotation/world-revision change restarts the interval.
- A blocked validation resets the interval and propagates the engine reason ID.
- Missing validation or commit callbacks fail closed.
- `stronghold_placement_try_commit()` is intended for an A-button rising edge. It revalidates on that same frame before invoking `commit()`.
- `commit()` must call the existing placement/order transaction. It must not directly create the finished building or alter economy state in this module. The existing simulation remains responsible for construction progress and workers.

The caller remains responsible for applying global input priority (Back/Start, then B cancel, then contextual actions) before calling the placement commit function.

## Deliberately not implemented here

No water, slope, occupancy, enemy-zone, building-footprint, or terrain-type rules are invented in this module. The MAP section semantics needed for those rules are still subject to the project's format/provenance gates. The real Stronghold validator and commit path are currently represented by callbacks only.

This slice is not yet wired into `main.c` or the diagnostic renderer's controller loop. The current main loop remains a hardware/asset-rendering milestone. The legacy `rts_input.c` is not included in the XEX CMake source list and has no matching `rts_input.h` in the repository tree; it is intentionally not activated as part of this change.

## Verification

Strict C17 host build:

```sh
gcc -std=c17 -O2 -Wall -Wextra -Werror -Ixbox360 \
  xbox360/map_tiles.c xbox360/map_projection.c xbox360/map_cursor.c \
  xbox360/world_placement.c xbox360/tests/test_world_placement.c \
  -o /tmp/test_world_placement
/tmp/test_world_placement
```

Sanitizer build uses `-fsanitize=address,undefined -fno-omit-frame-pointer` and runs the same test binary under ASan/UBSan.

Passing these tests verifies this portable module and fake callbacks only. It does not verify XDK runtime, Xenia gameplay, original-engine callbacks, or physical-console behavior.
