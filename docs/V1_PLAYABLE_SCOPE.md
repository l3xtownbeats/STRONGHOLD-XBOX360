# Stronghold Xbox 360 — full-port target and first playable milestone

**Status:** authoritative engineering and acceptance contract. The final product is the complete native PC-to-Xbox 360 port of Stronghold (2001), with all original campaigns, missions and game modes, full Russian localization, controller support, save/load, physical Freeboot/RGH/JTAG operation, a genuine project-owned native `default.xex`, separate JTAG/RGH XEX and verified GOD packages, SHA-256 manifests and technical documentation. The one-mission vertical slice below is an **intermediate engineering gate only**; it does not replace or narrow the final product. No milestone is complete without retained test evidence.

## Performance and stability contract

The mandatory project-wide performance acceptance profile is [PERFORMANCE_ACCEPTANCE_XBOX360.md](PERFORMANCE_ACCEPTANCE_XBOX360.md). It defines the 720p/60 FPS frame-time thresholds, large-battle stress tiers, Xenon three-core/six-thread and VMX128 strategy, Xenos/eDRAM constraints, memory pools, streaming I/O, save/load recovery, audio and physical-console soak tests.

The profile is a measurable target, not evidence that the current diagnostic XEX has achieved it. In particular, the current frame profiler does not yet report P50/P95/P99 percentiles, and no physical-console performance PASS is recorded.

## 1. First playable vertical slice — intermediate gate, not final release

Deliver one genuinely playable Stronghold (2001) campaign mission on Xbox 360 Freeboot/RGH/JTAG, using a native PowerPC/Xenon XEX and the Xenos renderer. This proves the first integrated gameplay loop only; the final product must subsequently contain the complete original game. It is not a PC emulator, an EXE wrapper, or a graphics-only asset viewer.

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

## 2. Deferred only until the first loop passes — mandatory in the complete port

Do not implement these before the complete v1.0 mission loop is accepted:

- Save/load and persistence.
- Autonomous lord AI; use deterministic/tunable scripted attack waves instead.
- Multiplayer.
- Map editor.
- Settings UI.
- Audio; integrate sound last, after gameplay acceptance.
- Save/load and audio are deferred only for the first playable-slice milestone. They remain mandatory for the complete Stronghold port and must satisfy sections 8–9 of the performance acceptance profile.
- The remaining campaign missions during the first slice. Keep the map/resource loader compatible; the final product must include and test every original campaign and mission.
- Applying the full HD-or-better asset set during the first loop. HD-ready pipeline compatibility is required from the beginning; activate verified quality upgrades after the base gameplay and packaging path is stable. HD improvements remain part of the intended final product where technically and legally supportable.

No feature outside the first-slice list may delay the first complete mission loop unless required for stability. Deferral is sequencing, not removal from the final product contract.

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

The repository's previously documented state is a native diagnostic/renderer scaffold, not a playable game. XEX compilation, asset decoding, a textured quad, a MAP preview, host tests, or Xenia profile success must not be described as completion of the mission loop or the final port. Milestones remain open until their exact exit criteria are evidenced. No claim of physical Freeboot mission acceptance or GOD acceptance is made by this scope document.


## 7. Implementation delta — portable mission lifecycle

The first portable gameplay-layer unit is now present under `game/`:

- `game/mission_flow.h/.c` implements menu → running → paused/resumed → victory/defeat → menu transitions.
- Simulation time is advanced explicitly in fixed ticks, only while the mission is running; overflow is rejected transactionally.
- Victory/defeat are supplied by the future mission/objective evaluator. This module intentionally does not invent Stronghold campaign conditions or balance values.
- The module is included in the Xbox 360 title source list and has a standalone host regression test in `game/tests/test_mission_flow.c`.
- Fast Track now compiles/runs that host test and includes `game/**` and the title CMake file in its PR path filter.

This is a lifecycle primitive, not an integrated front-end or playable mission. It is not yet called from `xbox360/main.c`; economy, worker/building simulation, unit orders, combat, scripted waves and objective evaluation remain unintegrated. The CI result for the new host test must be recorded from the run attached to the PR before this delta is treated as verified.


## 8. Owner-confirmed final product acceptance — mandatory

The final deliverable is one coherent, complete native game installation with all of the following:

1. **Project-owned native `default.xex`:** compiled for Xbox 360 Xenon/PowerPC and containing the ported game executable. It must not merely be a byte-for-byte copy/rename of another diagnostic XEX.
2. **Complete original Stronghold 2001:** working front end, simulation, rendering, economy, construction, workers, units, AI/behavior, combat, campaign progression and original gameplay rules.
3. **All original campaigns.**
4. **All original missions and game modes.**
5. **Full Russian localization:** every player-facing menu, HUD, mission, campaign, help/tutorial, notification and other relevant text; font glyph coverage and layout must be verified in runtime.
6. **Full Xbox 360 controller support:** navigation, selection, camera, building placement, orders, unit/squad control, pause/menus and any required text entry.
7. **Save/load:** robust versioned saves, validation, safe writes, recovery from interrupted/corrupt data and 100% recovery of valid test saves.
8. **Physical console compatibility:** stable operation and complete gameplay on actual Xbox 360 Freeboot/RGH/JTAG hardware. Xenia is diagnostic only.
9. **Complete GOD package:** reproducible, mountable and launchable, with physical-console mission acceptance.
10. **Separate JTAG/RGH XEX package:** correct folder structure, deployment instructions and independently verified launch.
11. **Integrity and documentation:** SHA-256 manifests for executables, packages and generated assets; reproducible build instructions, asset provenance/licensing, technical architecture, configuration and full test reports.

The native port must use the original PC game as its behavioral and content reference, while replacing desktop-specific platform/graphics/input/file/audio interfaces with Xbox 360-native implementations. Recompile the ported source for PowerPC/Xenon; do not launch or wrap the original PC executable.

### HD and source-quality requirement

Use the best technically compatible and lawfully distributable source assets available, including HD-or-better material where verified. Compare resources individually against the original: format, dimensions, palette/alpha, animation/frame layout, semantic identity, visual quality, provenance, runtime decode cost, storage/streaming cost and memory peak. Preserve original gameplay data and ensure a complete base-asset fallback. Do not wholesale substitute another edition's executable or resource archive, and do not make private/proprietary source payloads public. Quality improvements must be visible in the final game, not only in a standalone image viewer.

### Final acceptance rule

The port is complete only after the full original game can be launched and played through its campaigns/missions/modes on a physical Xbox 360, with full Russian localization and working controller/save-load, and after both GOD and separate JTAG/RGH XEX deliverables have been verified. A compile, CI pass, test fixture, asset parser, Xenia profile, one-mission slice or package-shaped archive alone never closes this requirement.
