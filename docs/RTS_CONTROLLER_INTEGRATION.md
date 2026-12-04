# Stronghold RTS controller and simulation bridge

**Branch:** `integration/v1-mission-xenia-fix`  
**Target:** Xbox 360 XAM/XInput, native Xenon XEX2; Xenia is a diagnostic runtime target.  
**Controller tick:** fixed `16,667 us` per successful XAM sample.  
**Safety:** this work changes title code and host tests only. No NAND/Flash operations.

## Implemented code slices

### 1. XAM input sample adapter

- `xbox360/rts_xam_adapter.h/.c` maps the XAM `INPUT_GAMEPAD` button bitfield, thumb axes and trigger values into `StrongholdRtsPadSample`.
- Button masks use the XInput layout: D-pad `0x0001..0x0008`, Start/Back `0x0010/0x0020`, shoulders `0x0100/0x0200`, face buttons `0x1000..0x8000`.
- XAM is the input path for the main XEX. SDL3 stays isolated to the standalone K4 diagnostic target.
- The main XEX samples XAM once in its frame loop and feeds the RTS state machine in **shadow mode**. This currently logs events and displays a HUD status line; it intentionally does not replace legacy diagnostic controls or claim gameplay execution.

### 2. Deterministic RTS input state

- `xbox360/rts_input.h/.c` defines IDLE, BUILD and COMMAND, fixed category values, four circular unit groups, focus and action outputs.
- Left stick: 12% dead zone and 35% linear / 65% cubic response.
- Right stick: 8% dead zone, linear response and Q16 focus coordinates snapped to a 32-world-unit grid.
- LB/RB: next/previous group; while held they also apply the requested 1.3x camera multiplier.
- Y: IDLE→BUILD, then BUILD↔COMMAND. B: IDLE.
- X emits a tower/farm/barracks template only in BUILD. A emits CONFIRM only outside IDLE.
- LT/RT are sampled **in the same A-confirm frame** in COMMAND. RT takes precedence if both triggers are simultaneously held; otherwise LT selects PATROL/HOLD, and no trigger selects MOVE.
- Fixed tick arithmetic uses integer Q16 values and microseconds. The main XEX passes 16,667 us; there is no wall-clock delta in the controller integration. The input module caps test/host hitch values above 100,000 us.

### 3. Focus and map-space conversion

- `xbox360/map_tiles.c` now exposes `stronghold_map_tile_index_from_xy()`, the tested inverse of `stronghold_map_tile_position()`.
- The fixed MAP tile arrays contain 80,400 serialized cells in a 400×400 global game-tile coordinate square; the inverse lookup rejects empty cells outside the diamond.
- Runtime map size comes from MAP section `1050`: a four-byte little-endian integer restricted to `160`, `200`, `300` or `400`. The implementation currently models smaller maps as a centered square within the 400×400 global coordinate domain, intersected with the legal diamond. This origin is a derived candidate, not yet proven against edge tiles from a real 160/200/300 MAP.
- `xbox360/map_directory.c` decodes section 1050 with the existing raw/PKWARE section reader and rejects absent, wrong-sized or unsupported values. The main XEX emits the decoded side length and a provisional centered-origin candidate as MAP telemetry.
- The Xenia-only profile computes exact 256-bin histograms for candidate one-byte MAP sections 1005/1006 and exploratory 1045/1049 when present. This is raw-data evidence only; it does not assign terrain, movement, water or building rules.
- `xbox360/rts_world.h/.c` converts a snapped focus into 32-unit world coordinates, tile coordinates and the verified serialized MAP tile ID, now with map-size-aware variants.
- `stronghold_rts_focus_project()` computes an isometric screen-space diamond using the viewport, zoom and camera Q16 offset. This math is host-testable.
- The current preview renderer uses a separate 200×200 palette preview. No cursor quad is drawn over it because that preview has not been proven to share the live 400×400 gameplay coordinate transform.

### 4. Build-zone validation

- `stronghold_rts_build_validate()` validates every cell in a bounded 1×1 through 8×8 footprint, accounting for quarter-turn rotation.
- The caller supplies cell facts through a deterministic callback: terrain height and flags for water, blocked terrain, occupancy, enemy buildings and enemy territory. The focused tile is the footprint anchor; the footprint extends in positive tile X/Y after the configured quarter-turn rotation.
- The production simulation now requires the section-1050 map size. Focus, build footprints and group-order targets outside the currently modelled active square are rejected before queue writes. Gameplay activation remains blocked until the candidate centered origin is checked against real MAP edge samples.
- The validator rejects missing/unknown map facts, cells outside the active MAP diamond, unknown flags, water, blocked tiles, occupied tiles, enemy buildings/territory and excessive height delta.
- It checks the entire footprint before any build order is queued. The first failing serialized tile is returned for diagnostics.
- **The production MAP-to-cell-facts adapter is not yet implemented.** The preview decoder does not expose proven live water, slope, occupancy or ownership layers. Until those semantics are source-verified, the production callback must fail closed rather than fabricate a green placement state.

### 5. Controller-to-simulation command bridge

- `xbox360/rts_simulation.h/.c` accepts a one-tick `StrongholdRtsInputOutput`.
- In BUILD, X resolves a unique, configured template blueprint and A uses the explicitly selected blueprint. Both paths validate the complete footprint first.
- Successful construction requests go into the existing bounded `StrongholdBuildOrderQueue`, which reserves resources atomically through `StrongholdInventory`.
- In COMMAND, A uses the trigger mode sampled in that same tick and expands the selected control group into individual orders for live, player-owned units only.
- Unit orders enter a bounded FIFO queue, capped at four complete 200-unit groups. A batch is validated for space and sequence overflow before any order is written.
- When CONFIRM and AUTO_TEMPLATE are present in one frame, CONFIRM has priority.
- This module queues commands; it does **not** yet run worker construction, unit pathing, combat, patrol AI or attack pursuit. Those simulation consumers remain to be integrated.

### 6. HUD

The main XEX draws a Russian RTS status line with the current mode, category, selected group and grid coordinate. The focus rectangle, validity colour and pulse animation are not drawn yet; the current preview image is not a live gameplay terrain target and has no validated focus overlay pass.

## Host regression tests

Fast Track contains dedicated builds for:

- `test_rts_input.c` — dead zones, mode transitions, group cycling, build-only X template and trigger-at-confirm semantics.
- `test_rts_xam_adapter.c` — XAM masks, sticks and triggers.
- `test_map_tiles.c` — exhaustive inverse round-trip for all 80,400 MAP cells, 160/200/300/400 active-square bounds and exact 256-bin one-byte-layer histograms.
- `test_map_directory.c` — section-1050 decoding and allowed-size validation.
- `test_rts_world.c` — focus conversion, isometric projection, map-size-aware focus and build-footprint rejection.
- `test_rts_simulation.c` — template/build confirmation, inventory reservation, invalid-zone rejection, group ownership filtering, atomic order batches and command dispatch.
- `test_rts_replay.c` — 512 fixed-seed ticks (seed 12345), repeat-run hash equality and focus-grid invariants.

The compile commands are single-line shell commands to avoid YAML/Bash line-continuation ambiguity. The latest observed Fast Track run predates the final controller/world/simulation integration and failed at an earlier doubled-backslash linker invocation; it is not evidence for or against the current head. No current-head CI PASS is claimed here.

## Remaining gates before activating gameplay controls

1. Continue validating the original Stronghold HD MAP payload for live terrain, water, movement/passability, occupancy and owner semantics. Section 1050 now provides the map extent, but the production cell-query adapter still must not guess what other layer IDs mean.
2. Build a source-verified blueprint catalogue: building IDs, categories, footprints, rotations and resource costs. No placeholder IDs may enter runtime.
3. Bind live unit roster, control-group selection and unit-order consumption to the mission simulation.
4. Apply RTS camera offsets to the live world camera and draw a focus diamond in the gameplay renderer, with valid/invalid/unknown feedback and pulse.
5. Wire BUILD/COMMAND actions into the mission loop behind verified data readiness; remove conflicting diagnostic bindings only after a playable input path exists.
6. Run current-head Fast Track, Xenia runtime validation, then physical Freeboot/RGH/JTAG gameplay tests. Host tests and preview rendering are not console acceptance.


## Runtime map-size binding — 2026-12-05

MAP section `1050` is now decoded as a four-byte little-endian map-side value and strictly accepts only 160, 200, 300 or 400. The base serialized layer domain remains 80,400 cells; the selected mission uses the centered active square inside the 400×400 global coordinate space, intersected with the existing legal diamond.

New APIs:
- `stronghold_map_directory_get_map_size()`
- `stronghold_map_tile_index_from_xy_for_size()`
- `stronghold_rts_world_from_focus_for_map_size()`
- `stronghold_rts_focus_project_for_map_size()`
- `stronghold_rts_build_validate_for_map_size()`

`StrongholdRtsSimulation.map_size` is now mandatory. BUILD focus, full building footprints and COMMAND order targets all fail closed when their coordinates lie outside the selected mission extent. The main XEX logs the decoded section-1050 size and centered origin, but RTS remains in shadow mode; no live mission adapter or command consumer has been activated.

Source basis: [Sourcehold MAP section overview](https://github.com/sourcehold/sourcehold-wiki/blob/master/Map-sections-overview.md) identifies section 1050 as the map size and records the accepted 160/200/300/400 values. The centered origin is an engineering inference from the fixed 400×400 global coordinate transform, not a value stored in section 1050. The Sourcehold wiki also notes that some interpretations primarily reflect Crusader maps. Verify the origin against actual mission edge cells before treating map-sized coordinates as gameplay-ready.

Verification boundary: regression fixtures were added for all four sizes, an unsupported value, off-map focus, and footprint spillover. No current-head GitHub Actions run or physical Xbox 360 test has yet been observed for this change.


**Additional release gate:** section 1050 proves the map-side value, not the exact origin of a smaller map inside the global 400×400 tile domain. The centered-origin model is provisional and remains fail-closed for gameplay until original MAP edge samples or editor/runtime evidence confirm it.
