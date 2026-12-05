# Native Gameplay Source Audit V1

Audit date: 2026-12-05  
Repository: `l3xtownbeats/STRONGHOLD-XBOX360`  
Audited ref: `f28efa1c79707e6ced566d7ab989552dc3122858`  
Scope: public repository tree and the native Xbox 360 target source list. No proprietary archive was extracted or copied.

## Executive result

The repository contains a substantial Xbox 360 diagnostic/runtime scaffold and several independently implemented RTS-support modules. The audited tree does **not** contain the original Stronghold PC gameplay source tree or a verified source-level port of its authoritative simulation.

The README explicitly labels the XEX2 output as a diagnostic/native-port scaffold, not a complete playable game. The CMake target is assembled from the `xbox360/` implementation files listed below. No original Stronghold PC engine project, original gameplay source directory, or native game-source import target was found in the audited 278-file Git tree.

Therefore, the next engineering milestone must not be presented as completion of the original building system. It must first establish source/data provenance and authoritative gameplay semantics.

## What is present

### Native target and platform layer

The CMake target compiles `main.c`, platform file access, SHBE decoding, rendering, input, camera, map parsing/rendering, graph pathfinding, unit movement/selection, inventory, build queue, and placement/build-order adapters into the Xbox 360 XEX target.

These files provide useful native infrastructure, but their presence alone does not establish parity with the original Stronghold executable.

### MAP and visual asset pipeline

Present modules include:

- `map_decode.c`, `map_directory.c`, `map_tiles.c`;
- `map_graph_builder.c`, `graph_pathfinder.c`;
- `map_projection.c`, `map_mesh.c`, `map_render.c`, `map_gpu.c`;
- GM1/TGX host-side inspection and baking tools.

The repository documentation describes MAP preview/visualization and explicitly warns against assigning gameplay semantics to unverified MAP sections. Preview tiles and render meshes must not be treated as authoritative construction, terrain, territory, or simulation state.

### RTS-support abstractions

Present modules include:

- `economy_inventory.c` — generic bounded resource ledger;
- `build_order_queue.c` — generic queue and reservation transactions;
- `placement_feedback.c` and `validated_build_order.c` — fail-closed callback contracts;
- `unit_movement.c`, `unit_selection.c`, `control_groups.c`.

These are native support implementations and tests. The inventory header itself says resource names, production rates, food consumption, taxes, prices and building costs must come from a version-verified Stronghold rules table. No such authoritative table is supplied by the audited public target sources.

The earlier validated-build-order adapter is only an enqueue bridge. It does not create building entities, dispatch workers, simulate construction, implement production, or persist buildings in save data.

## Missing authoritative gameplay integration

No verified original implementation/data was found in the audited public tree for:

1. Original building blueprint catalogue, dimensions, footprints and rotation transforms.
2. Authoritative construction placement checks: terrain class, slope, water, occupancy, territory, adjacency and restrictions.
3. Original resource IDs, costs, stockpile rules, production/consumption rates and transaction timing.
4. Worker AI/task assignment, path-to-site behavior, construction stages, material delivery and completion.
5. Building entity registration, ownership, damage, production and destruction lifecycle.
6. Original save/load structures for map state, resources, units, buildings and unfinished construction.
7. Original campaign/script/event logic and the full gameplay UI/menu flow.

Some generic or reverse-engineered support modules exist, but they are not substitutes for these verified game rules.

## Required source intake before implementing native parity

For each supplied source package, record privately and verify:

- legal source provenance and exact edition/version/build;
- archive and extracted-file SHA-256 manifests;
- original project/build files and compiler assumptions;
- source modules for simulation, construction, economy, workers, entities, persistence, scripts and UI;
- data schemas for map layers, blueprints, resources, units and save games;
- dependencies, asset formats, endian assumptions, pointer/ABI assumptions and platform-specific code.

Then create a source-to-Xenon port matrix: original module → source file/version/hash → required platform changes → Xbox implementation → parity tests. Do not copy proprietary source/assets into public GitHub commits or releases.

## CI status and independent blocker

At this audit point, the latest PR #39 workflow run on the audited branch completed with failure. The smoke job passed. The GATE-A job reached the broad host-test stage and stopped at `tools/tests/test_public_asset_exclusion.py`, which rejected the proprietary multi-volume RAR files already present under `ARHIVE/`. The failure is an asset-publication policy guard, not a failing assertion in the new placement/build-order unit tests.

The workflow skipped subsequent host static analysis, pinned XSDK build and XEX2 generation after that fail-fast stop. Do not report the latest GATE-A as passing. Do not delete, rename, rewrite, extract, or republish the archive volumes as an automatic workaround. Resolve the repository's private/public asset-source boundary through an owner-approved process, preserving the existing immutable archive lock and review requirements.

The separate smoke job passing does not prove gameplay or hardware compatibility. Xenia gameplay acceptance and physical Xbox 360 acceptance remain unverified.

## Acceptance criteria for the next gameplay milestone

A native building-system milestone is acceptable only when:

- every rule and data table is traced to a verified original source or documented binary analysis;
- placement validation uses the complete rotated footprint and authoritative live map state;
- costs and reservations match original timing and cancellation semantics;
- workers actually receive and execute construction tasks;
- construction advances in the real simulation and registers a building entity on completion;
- save/load round-trips both completed buildings and in-progress construction;
- deterministic host tests cover original-game reference cases;
- the same path is built into the pinned Xenon XEX and exercised in Xenia, followed by physical-console validation.

Until these conditions are met, describe the code as native infrastructure/scaffolding, not a complete or playable Stronghold port.


## Follow-up audit: orphan RTS prototype files

A second pass compared the complete `xbox360/` Git tree against the actual CMake source list and headers:

- `xbox360/rts_input.c` exists, but its included `rts_input.h` is absent from the audited Git tree and the file is not listed in `STRONGHOLD_SOURCES`.
- `xbox360/tests/test_rts_simulation.c` exists and includes `rts_simulation.h`, but neither `rts_simulation.h` nor `rts_simulation.c` exists in the audited tree. The test is not part of the checked-in CMake target or the observed fast-track host-test command.
- Consequently, this test file is not evidence that a functioning RTS simulation or building-placement pipeline is integrated. It is an orphaned prototype/test artifact and must not be cited as a passing gameplay test.
- The production `xbox360/main.c` identifies itself as an asset probe/first MAP renderer and explicitly says campaign/game logic is not integrated. `xbox360/README.md` independently describes the current executable as a hardware bring-up and original-asset rendering milestone, not a complete playable game.
- `unit_movement.c` contains reverse-engineered movement calculations with an OpenSHC-derived basis. It is a useful research implementation, but it does not prove complete Stronghold 1 worker AI, task dispatch, collision, or campaign simulation parity.

This reinforces the integration boundary: do not wire the orphan RTS files into the production target by merely inventing their missing headers. Either recover the exact intended source and tests with provenance, or replace the prototype with adapters driven by verified Stronghold 1 rules and reference cases.
