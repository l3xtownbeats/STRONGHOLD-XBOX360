# Native engine source-reuse audit — Stronghold 1 / Xbox 360

Date: 2026-12-05
Target: Stronghold (2001 / HD data layout), Xbox 360 Xenon PowerPC, Freeboot/RGH/JTAG
Status: source-selection decision; no external implementation code copied by this note

## Decision

Do not replace the current native C17/XSDK project with a third-party engine checkout. No reviewed public candidate is a complete, functionally accurate, native-ready Stronghold 1 engine that can be directly built as the requested Xbox 360 title.

The project remains a native reimplementation: XSDK compiles this repository's C sources into Xenon PowerPC XEX2. This is not a recompilation of Firefly's original PC executable; the original x86 game binary is not source code and cannot be mechanically recompiled for Xenon.

## Candidate review

### 1. sourcehold/Sourcehold — Stronghold 1, MIT

Pinned comparison revision: `779cc325103148eb85f1ae16790c196d50d5059e`

Primary references:
- https://github.com/sourcehold/Sourcehold/tree/779cc325103148eb85f1ae16790c196d50d5059e
- `src/GameMap.cpp`, `src/Game.cpp`, `src/GameManager.cpp`
- `src/GUI/MainMenu.cpp`, `src/GUI/MenuUtils.cpp`
- `LICENSE`, `README.md`

Useful material:
- Stronghold 1-specific resource naming, text-section and front-end references.
- Asset-container and GUI behavior that can be independently cross-checked against the user's HD files.
- MIT source is suitable for reference and, after per-file review, possible reuse with attribution and retained notices.

Limits confirmed in the pinned source:
- The README labels the implementation early-stage and says it is not intended to be a 100% accurate source port.
- `GameMap::LoadFromDisk` delegates to the map parser, while the current `GameMap` construction/render path still contains random tile generation.
- `GUI/MainMenu.cpp` still marks selected campaign mission start as TODO.
- `GUI/MenuUtils.cpp` still marks the load dialog as TODO.
- The project depends on SDL2, OpenAL, FFmpeg, EnTT and other desktop-oriented components; these cannot be dropped into the Xenon target as-is.

Decision: use as a pinned Stronghold 1 reference for UI keys, assets and file behavior. Do not treat it as a complete gameplay engine or import a desktop dependency stack into XEX.

### 2. sourcehold/OpenSHC — Stronghold Crusader, GPL-3.0

Primary reference:
- https://github.com/sourcehold/OpenSHC
- Current README identifies the target as Stronghold Crusader 1.41 and describes a hook-based DLL loaded into the original game.

Useful material:
- Reimplemented Crusader mechanics can be research references for generic RTS algorithms.
- Existing project code already labels the unit terrain/climb/moat movement branch as Crusader-derived fallback behavior.

Limits:
- Crusader is not Stronghold 1. Unit, economy, campaign and map semantics must not be presumed identical.
- The project is a DLL/hook implementation for the Crusader executable, not a standalone Xenon engine.
- GPL-3.0 provenance must be recorded for any source actually copied or adapted; no OpenSHC code is imported by this audit.

Decision: use only for behavior hypotheses and algorithm comparisons. Every Stronghold 1 behavior must be independently verified against Stronghold 1 source data, the original executable/reference behavior, or repeatable tests before it becomes authoritative.

### 3. leidav/Castlekeep — Stronghold 1, GPL-3.0

Primary reference:
- https://github.com/leidav/Castlekeep
- Reviewed files: `src/game/game.cpp`, `src/game/world.cpp`, `src/game/world.h`, `src/input_manager.cpp`.

Useful material:
- A small C++ arena-based application structure and basic renderer/input separation.

Limits confirmed in the source:
- The game startup loads assets and generates randomized terrain.
- The world implementation places a generated test building; it does not load and simulate a complete original Stronghold campaign.
- The input manager is keyboard/mouse oriented.
- The repository is a small prototype, not a production game engine.

Decision: architecture inspiration only. No code imported.

## Native project architecture retained

The current repository uses a native C17/XSDK/XEX2 target and keeps platform code separated from portable game logic:

- `xbox360/platform_file.c`: bounded Xbox `Nt*` file I/O.
- `xbox360/map_directory.c`, `map_tiles.c`, `map_graph_builder.c`: map-container structure, typed layers and candidate movement graph.
- `xbox360/graph_pathfinder.c`: generic bounded path search; it deliberately does not define Stronghold map passability.
- `xbox360/economy_inventory.c`, `build_order_queue.c`: transactional resource reservations and construction-order storage; game-specific resource IDs/costs still require verified rules.
- `xbox360/unit_selection.c`, `unit_movement.c`, `control_groups.c`, `pad_commands.c`, `rts_input_router.c`: portable input and unit-system components. The router is an integration seam; it is not yet attached to a real Stronghold world simulation.
- `game/tex_reader.c`, `locale_runtime.c`, `campaign_text.c`, `main_menu_text.c`, `dialog_text.c`: native Russian text-resource runtime and bounded text-key resolvers.

## Next implementation order

1. Close the Stronghold 1 MAP semantic gate: establish exact meaning, ownership and per-tile invariants for terrain height, logic/passability, texture and object/building sections using the source-locked Stronghold 1 corpus. Do not promote Crusader section meanings by analogy.
2. Define the canonical Stronghold 1 world state from verified records: map grid, players/owners, units, buildings, resources, timers and mission state. Every field must have a source or a documented testable rule.
3. Connect the input router to that canonical world state. Add cursor hit-testing, rectangle selection, move/attack/build commands only after map/world adapters supply verified entity and tile semantics.
4. Integrate deterministic simulation systems (movement, pathfinding, economy, building completion, combat and AI) against the canonical state, with replayable fixtures and state-invariant tests.
5. Design save/load around the canonical world snapshot and a verified original `.sav`/campaign-save sample. Do not finalize a private save format before the state schema and original save compatibility boundary are known.
6. Build interactive menus, campaign selection, mission transitions, objectives/HUD, audio/video/subtitles and all remaining Russian UI from source-backed UI states.
7. Close the private-asset, Xenia real-data and physical-console gates. GOD stays blocked until a lawful real sample and console mount/launch evidence exist.

## Acceptance boundary

This audit is a research/documentation deliverable. It does not add gameplay, save/load, a GOD writer, or physical-console evidence. Current CI success proves the specified host checks and XEX2 build for the exact commit; the Xenia profile is still diagnostic-only, and private MAP/GM1 gates remain pending.
