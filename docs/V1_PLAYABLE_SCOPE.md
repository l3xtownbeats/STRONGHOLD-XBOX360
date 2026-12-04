# Stronghold Xbox 360 — v1.0 playable-slice scope

**Status:** authoritative product scope for the first playable release. This document supersedes broader feature targets and earlier milestone ordering where they conflict. It does not mark any milestone complete by declaration; evidence from builds and runtime tests is still required.

## 1. v1.0 definition of done

Deliver one genuinely playable Stronghold (2001) campaign mission on Xbox 360 Freeboot/RGH/JTAG, using a native PowerPC/Xenon XEX and the Xenos renderer. It is not a PC emulator, an EXE wrapper, or a graphics-only asset viewer.

The vertical slice must contain all of the following in one mission and one supported map:

- Front-end menu and mission start.
- Pause and resume.
- Economy tick: resource production/consumption, stockpiles, gold and population.
- Construction placement, building state and construction workers.
- Peasants/workers and military units with selection and orders.
- Combat and damage/death resolution.
- Scripted enemy attack waves on timers (no lord AI in v1.0).
- Explicit mission victory and defeat conditions and their screens.
- A complete start-to-finish mission loop, playable with the Xbox 360 controller.

A RAM-only session is acceptable. State may be lost on process exit or reboot.

**Release acceptance:** start the mission from the menu, play the complete economy/build/combat loop, defeat or survive the scripted waves, and reach the correct victory/defeat screen on a physical Freeboot console. A compiled XEX, a map preview, a renderer demo, host tests, or Xenia-only execution is not acceptance.

## 2. Explicitly out of scope until the loop passes

Do not implement these before the complete v1.0 mission loop is accepted:

- Save/load and persistence.
- Autonomous lord AI; use deterministic/tunable scripted attack waves instead.
- Multiplayer.
- Map editor.
- Settings UI.
- Audio; integrate sound last, after gameplay acceptance.
- The remaining campaign missions. Keep the map/resource loader compatible; smoke-test 2–3 maps, but ship/test one mission.
- Shipping or applying HD content. HD *pipeline compatibility* is required from the beginning; HD content activation is a later milestone.

No feature outside the list in section 1 may delay the first complete mission loop unless it is required to make that loop stable.

## 3. Milestones and formal exit criteria

A milestone closes only with recorded evidence for every criterion in its row. “Build succeeds” is never a substitute for runtime acceptance.

| # | Milestone | Required work | Formal exit criterion |
|---|---|---|---|
| 1 | Toolchain and shell | Pinned libxenon/XSDK toolchain, native XEX skeleton, on-screen text, controller polling | Stable XEX prints a runtime log and responds to controller input on the target console |
| 2 | Resource ingestion | Read base `data/` from FAT USB or GOD; big-endian-safe readers and checked bounds for resource wrappers/indexes | Every required resource index parses and is logged without errors on physical console |
| 3 | Map renderer | Tile batching, camera movement from stick, 720p render target, stable frame pacing | Entire selected map renders without tearing/artifacts at 60 fps on target console; report measured frame-time distribution |
| 4 | Simulation core (PC) | Deterministic tick, economy, buildings, workers, resources, gold, units, orders and combat | A playable simulation slice on PC with keyboard/mouse; deterministic tests cover core state transitions |
| 5 | Mission loop (PC) | Mission scripting, timed attack waves, victory/defeat rules and screens | Mission can be started and completed through a terminal victory or defeat screen on PC |
| 6 | Console integration | Port the same simulation core; controller-first selection/orders; stick cursor speed and deadzone; memory/CPU profiling | The same complete mission is playable from start to terminal screen on physical Freeboot console |
| 7 | GOD delivery | Reproducible packaging and deployment instructions | Clean-console GOD build launches and completes the mission; independent rebuild follows repository instructions |
| 8 | HD content activation (optional, after 7) | Enable HD pack content and Base/HD configuration switch | Base and HD configurations both run on the accepted GOD build without crashes; base fallback works |

### Gate discipline

- Milestones 4–5 are host-side development gates; they do not prove Xenon compatibility.
- Milestone 6 must run the same simulation rules as the PC build. Do not fork gameplay semantics for console.
- Record hardware, build SHA, map/mission ID, controller path, frame-time statistics, memory peaks and result for every console acceptance run.
- Keep Xenia as a development smoke/diagnostic target. It cannot replace physical Freeboot acceptance.
- Do not claim 60 fps based on a configured target or a short renderer-only sample; capture measured frame pacing during full-map rendering and gameplay.
- Never relax CRC, resource bounds, archive integrity or runtime-fatal checks to make CI green.

## 4. Architecture required from day one

### 4.1 Native engine boundaries

Keep the simulation independent of platform I/O and rendering:

- `game/`: deterministic simulation state, fixed-step tick, economy, building rules, worker/unit state machines, orders, combat, mission scripting and win/loss rules.
- `engine/`: resource catalog/decoders, map representation, sprite/texture cache, batching, camera, UI layout and render submission.
- `platform/xbox360/`: Xenon/Xenos backend, controller input, clock/tick scheduling, memory allocator, file access and (later) audio.
- `platform/host/`: PC input/window/timing backend for fast simulation and mission-loop development.
- Shared interfaces must not expose XDK/libxenon types to `game/`. Keep game logic portable C/C++ and deterministic.

The PC and Xbox builds must compile the same gameplay source. Use fixed-step simulation with an explicit accumulator and bounded catch-up; render interpolation must not mutate simulation state. Seed scripted randomness deterministically and log the seed.

### 4.2 Render and UI pipeline — HD-ready, base assets only before milestone 7

Design the production renderer now so HD content later requires data/configuration changes, not rewrites of `game/` or `engine/`:

- Sprite/texture descriptors accept arbitrary source dimensions; do not encode original asset dimensions into draw logic.
- Render internally to a 1280×720 target for v1.0. Keep output scaling separate so 1080p output can be added later without changing game-space coordinates.
- UI uses a logical reference canvas and aspect-aware scale/letterbox rules. Scale layout and glyph metrics; do not stretch the original pixel grid indiscriminately.
- The tile/sprite batcher groups by texture/material and supports source rectangles, pivots, tint, alpha, clipping and per-sprite dimensions. Preserve a point-sampled path for pixel-art/base assets and allow filtered sampling for HD assets.
- Resource identity is a normalized relative path plus a manifest entry, not a hardcoded texture ID or fixed dimensions.
- Until milestone 7 passes, load only legally owned base/original assets. Do not add, bake, or publish HD content as a v1.0 dependency.

### 4.3 HD overlay lookup contract

After milestone 7, an optional HD pack may mirror the base `data/` directory structure:

```
data/
  maps/...
  textures/...
  ...
data_hd/
  manifest.json
  maps/...
  textures/...
  ...
```

For each base resource request, the loader:

1. Normalizes the relative path and rejects traversal/absolute paths.
2. If HD mode is enabled, checks the HD manifest and then the corresponding HD path.
3. Validates manifest version, dimensions, format, declared size and SHA-256 before admitting the resource.
4. Falls back to the exact base `data/` resource if the HD entry is absent or invalid.
5. Logs whether the resource came from HD or base and why a fallback occurred.

The overlay must not require edits to `game/` or `engine/`; only the resource resolver, pack manifest/configuration and content are involved. The Base/HD switch is configuration-driven. Missing HD files are normal and must never fail mission loading.

Distributable HD content is limited to project-created redraws/upscales/generation by project contributors or assets explicitly licensed for redistribution (CC0/CC-BY with provenance and license records). Steam HD Edition assets, third-party fan remasters, Firefly-derived assets and other copyrighted derivatives must not be committed, packaged, uploaded to CI, or redistributed. Privately held source material stays outside the repository and release artifacts.

### 4.4 Texture memory and streaming contract

- Define a configurable texture-pool budget in a versioned runtime config; reject zero, overflowed or over-budget values at startup.
- Track resident bytes, allocation size, last-use frame, pin/reference count and source tier per texture page.
- Keep frequently used UI/terrain pages resident; stream infrequent pages from USB/HDD through bounded asynchronous I/O.
- Evict only unpinned pages with no in-flight GPU references. GPU fence completion is required before reclaim/reuse.
- Add hard assertions and structured logs for pool overflow, allocation failure, invalid dimensions, failed decode, stale GPU reference and failed eviction.
- Texture upload and draw submission must remain separate from resource decoding. No runtime GM1/TGX bake step; prepare supported runtime formats offline.
- Profile worst-case map traversal and scripted battle, not only the title screen. Record peak CPU heap, GPU allocations, texture-pool residency and I/O stalls.

### 4.5 Video and audio

Video is not part of v1.0. If later enabled, reuse the existing Sourcehold Bink-capable decoder where compatible. Convert HD video to a container already supported by the runtime during offline package preparation; do not introduce expensive runtime transcoding. Audio remains the final subsystem after the gameplay loop passes.

## 5. Immediate execution order

1. Freeze this scope as the release contract; reconcile README/roadmap claims with measured evidence.
2. Stabilize the native shell and input on physical console; close the outstanding GPU-fence diagnostic without bypassing synchronization.
3. Finish the resource catalog/index parser and prove it on console with base data.
4. Implement the HD-ready sprite/texture descriptors and tile batcher while loading base assets only.
5. Build the portable deterministic simulation core on PC.
6. Implement and pass the single scripted mission loop on PC.
7. Port the same core to Xenon; complete the full controller-driven mission and profile it on physical console.
8. Produce and independently verify the GOD package.
9. Only after milestone 7: enable optional HD content overlay and Base/HD switching.

## 6. Current status — not accepted by this scope

The repository's previously documented state is a native diagnostic/renderer scaffold, not a playable game. XEX compilation, asset decoding, a textured quad, a MAP preview, or Xenia profile success must not be described as completion of the mission loop. Milestones 1–7 remain open until their exact exit criteria above are evidenced. No claim of physical Freeboot mission acceptance or GOD acceptance is made by this scope document.


## 7. Implementation delta — portable mission lifecycle

The first portable gameplay-layer unit is now present under `game/`:

- `game/mission_flow.h/.c` implements menu → running → paused/resumed → victory/defeat → menu transitions.
- Simulation time is advanced explicitly in fixed ticks, only while the mission is running; overflow is rejected transactionally.
- Victory/defeat are supplied by the future mission/objective evaluator. This module intentionally does not invent Stronghold campaign conditions or balance values.
- The module is included in the Xbox 360 title source list and has a standalone host regression test in `game/tests/test_mission_flow.c`.
- Fast Track now compiles/runs that host test and includes `game/**` and the title CMake file in its PR path filter.

This is a lifecycle primitive, not an integrated front-end or playable mission. It is not yet called from `xbox360/main.c`; economy, worker/building simulation, unit orders, combat, scripted waves and objective evaluation remain unintegrated. The CI result for the new host test must be recorded from the run attached to the PR before this delta is treated as verified.


## 8. Implementation delta — construction and resource integration

The next portable simulation unit now connects the existing transactional inventory and FIFO build-order queue:

- `game/construction_sim.h/.c` owns a bounded construction world with inventory, pending orders, builder workforce and completed-building records.
- Enqueue reserves the supplied material costs atomically through the existing inventory/build-queue APIs. Failed reservations do not create an order or partially reserve resources.
- Queued and completed buildings reserve their target tile; duplicate tile placement is rejected.
- Each simulation tick starts the next FIFO order when builders are available. Assigned builders contribute the configured work rate in parallel; per-blueprint work requirements are supplied by scenario/game data, not guessed constants.
- Completion commits the reserved costs and records the completed building. Cancellation releases the reservation and clears active progress when applicable.
- The module is linked into the Xbox 360 title source list and has host tests for resource reservation/commit, construction progress, tile exclusion, cancellation, insufficient stock and zero-builder behavior.
- Fast Track compiles and runs the new construction integration regression test.

This is still a bounded construction/economy primitive, not a complete Stronghold worker simulation: it currently represents builders as an assigned workforce count, does not create/map individual peasant entities, does not implement resource production/consumption/tax rules, and is not yet wired to mission input/rendering. Those remain open integration tasks.
