# Xbox 360 performance and stability acceptance profile

**Status:** mandatory engineering target; hardware acceptance is still pending.  
**Target title:** Stronghold (2001), native PowerPC/Xenon XEX2, Xenos renderer.  
**Baseline mode:** 1280×720 internal render, console output scaler may produce progressive 1920×1080.  
**Evidence rule:** a configured target, host test, XEX build or Xenia run is not a physical Xbox 360 performance PASS.

This document turns the performance requirements into repeatable engineering measurements. Values marked **target** are project acceptance thresholds; measured console data decides whether the build passes. Do not silently lower a target to make CI green. Any proposed change requires a recorded benchmark, reason and explicit revision.

## 1. Hardware constraints that shape the implementation

The Xbox 360 Xenon processor has **three physical PowerPC cores and six hardware threads** (two SMT threads per core), with VMX128 vector capability. Six hardware threads are not six independent physical cores. The Xenos GPU uses the shared 512 MiB GDDR3 memory pool and a separate 10 MiB eDRAM render cache. The eDRAM is not an extra 10 MiB general-purpose heap.

- Schedule CPU work for three physical cores / six hardware threads. Measure per-core contention and leave headroom for kernel, XAM and I/O activity.
- Treat VMX128 as a measured optimization path for SIMD-friendly batches; keep scalar reference implementations and compare deterministic outputs.
- Keep the main frame targets and depth/stencil/render surfaces within a measured eDRAM layout. Do not assume that arbitrary 720p multisample surfaces fit the 10 MiB eDRAM.
- All runtime memory budgets must use actual allocator/query results on the target kernel. The nominal 512 MiB physical pool is shared and must not be treated as 512 MiB available to the title.
- Prefer bounded allocations and pools, explicit ownership, and release only after GPU references complete.

Architecture references: [Free60 Xenon CPU notes](https://github.com/Free60Project/wiki/blob/master/docs/Hardware/Console/Xenon_(CPU).md), [Penn CIS 501 Xbox 360 architecture lecture](https://acg.cis.upenn.edu/milom/cis501-Fall12/lectures/12_xbox.pdf), and [Architecture of Consoles — Xbox 360 / Xenos](https://github.com/flipacholas/Architecture-of-consoles/blob/master/articles/xbox-360.Rmd.md).

## 2. Core performance targets

| Metric | Target | Measurement / acceptance |
|---|---|---|
| Internal render resolution | 1280×720 progressive | Confirm actual render target dimensions in runtime telemetry |
| Display output | Configurable, including progressive 1920×1080 through console scaler | Record render size separately from output timing; never call scaled 1080p native 1080p rendering |
| Frame rate | 60 FPS target | 16,667 μs frame budget |
| Sustained gameplay | Rolling 1-second windows average at least 59.0 FPS during the defined acceptance scene | Report every window; no discarding slow windows |
| Frame pacing | P95 frame time ≤16,667 μs; P99 ≤20,833 μs | Measure from per-frame timestamps, not only average FPS |
| Critical stalls | Zero frames >50,000 μs during a 30-minute loaded gameplay run | Loading screens are separately measured and labelled; no hidden exclusion of gameplay stalls |
| Renderer correctness | No visible tearing, missing sprites, Z/order errors, corrupt textures, flicker or persistent visual artifacts | Capture fixed camera positions and repeatable scenes |
| Input responsiveness | P95 controller-to-visible-response ≤100 ms | Record timestamped input and first corresponding rendered response |
| Simulation integrity | Zero dropped/duplicated simulation ticks; deterministic replay checksum remains identical for a fixed seed/input stream | Test on host and compare the same gameplay core on console |

A one-second FPS counter is diagnostic only. The acceptance report must include P50/P95/P99 frame-time percentiles, maximum frame time, count of frames over 16.667/20.833/50 ms, and each one-second window. The current frame profiler tracks a one-second average, maximum and >50 ms count; percentile histograms/samples are a required instrumentation improvement before full performance acceptance.

## 3. Large-battle performance

Large battles are a first-class acceptance scene, not an optional stress demo.

Create deterministic stress scenarios with 128, 256, 512 and 1,024 active units, plus at least one maximum-density scenario derived from the actual campaign/map content. Record unit composition, active buildings, projectiles, path requests, visible sprites, effects and camera movement. Synthetic stress scenarios complement but do not replace real campaign battles.

Acceptance requirements at the declared supported maximum:
- Preserve the 60 FPS target and frame-time thresholds in section 2.
- Preserve the original simulation tick rate and gameplay outcomes. Do not skip AI, movement, collision, combat or economy updates to protect FPS.
- No lost unit orders, duplicate damage, frozen units, pathfinding deadlocks, or delayed scripted waves.
- If GPU load becomes limiting, use measured render-side controls (visibility culling, batching, texture LOD/resolution tiers, effect density) before changing simulation semantics.
- Pathfinding must use bounded work queues, reusable workspaces, deterministic tie-breaking and shared/coalesced requests where valid. Do not run a fresh unbounded full-map search for every unit on every frame.
- Measure CPU time separately for simulation, pathfinding, resource streaming, render preparation and presentation. Record per-core/per-thread utilization where the runtime tooling permits.

The performance report must include at least 10 repeatable battle runs per population tier and identify the worst-case scenario. A tier passes only when the exact build SHA, scenario ID and input seed are recorded.

## 4. Xenon CPU, SMT and VMX128

### CPU work distribution
- Design the job system around three physical cores and six hardware threads, not six independent cores.
- Keep the main simulation state deterministic. Parallelize independent preparation/batch work first; partition mutable gameplay state only where ownership and synchronization are explicit.
- Avoid oversubscription, spin-wait loops, false sharing and locks held across I/O or GPU waits.
- Do not pin roles to specific hardware threads until a physical-console profile demonstrates a benefit. System/kernel contention and SMT sibling interference must be measured.
- Use fixed-step simulation with bounded catch-up. A backlog is a reported performance failure; silently dropping simulation steps is forbidden.

### VMX128
Evaluate vectorization for suitable operations such as bulk transforms, visibility tests, particle updates, color conversion, audio mixing and independent path-cost calculations. Use VMX128 only when:
1. the compiler/toolchain emits the intended instructions;
2. scalar-vs-vector tests are bit-exact or have an explicitly approved numeric tolerance;
3. representative physical-console profiling shows a net improvement;
4. alignment, tail handling and big-endian data access are tested.

Keep scalar fallbacks. Do not vectorize branch-heavy or memory-bound code merely to claim VMX128 usage.

## 5. Xenos GPU, eDRAM and graphics quality

- Internal frame: 1280×720. Console scaling to 1080p is an output mode, not evidence of a 1920×1080 internal framebuffer.
- Keep colour/depth/stencil layouts, resolves and optional MSAA inside the measured eDRAM budget. Start with the simplest validated layout; enable higher sample counts only after a hardware allocation/resolve test.
- Batch sprites and terrain by texture/material; minimize redundant state changes and draw submissions. Track draw calls, submitted vertices/indices, texture switches, upload bytes and GPU wait time.
- Use point sampling for original pixel-art and exact legacy UI where required. Use filtered sampling for photographic/HD artwork and suitable sprite tiers; validate edge halos, alpha and colour-space handling.
- Keep HD source assets at their verified source resolution in the asset pipeline. The renderer may select an appropriate mip/LOD or sample the high-resolution asset into the 720p target; do not destroy the best source by overwriting original game assets with downscaled copies.
- Use atlas packing only when frame bounds, pivots, animation sequence, direction and per-frame metadata are known. Never infer gameplay sprite UVs from a contact sheet or Help illustration.
- Use mipmaps for assets that materially benefit from minification, after measuring their memory cost. A full mip chain adds roughly one-third to the base texture storage; do not generate it blindly for all assets.
- Record the Xenos tiled allocation footprint, not only the raw RGBA byte count. Round-up/page allocation, staging copies and temporary old/new textures all count against the budget.

### 1080p SHBE V5 constraint
The current V5 1920×1080 RGBA8 SHBE file is 8,294,424 bytes, below the current 8 MiB whole-file read cap of 8,388,608 bytes. This verifies file-size compatibility only. It does not prove that six such images can be resident simultaneously, that each resulting Xenos tiled texture fits a particular pool, or that gameplay frame pacing is unaffected. The runtime's one-artwork-at-a-time replacement path is the correct starting point; texture upload and temporary overlap must be measured on hardware.

## 6. RAM, texture pools and fragmentation

The current source defines a 96 MiB runtime texture-budget ceiling and 64 KiB allocation rounding in `xbox360/resource_budget.h`. This is a guard value, not a measured statement of available GPU memory or a complete process memory budget.

Required policy:
- Query/measure actual title-available memory at startup on each supported Freeboot/kernel configuration.
- Compute effective budgets from measured availability and retain at least 32 MiB emergency/headroom reserve after the worst-case gameplay allocation. The 96 MiB texture ceiling remains an upper guard until physical profiling justifies a different value.
- Track current, peak and high-water bytes for game state, pathfinding workspaces, map data, CPU asset cache, GPU textures, audio buffers, save buffers and I/O staging.
- Track allocation count, largest free block, failed allocations, fragmentation indicators, resident texture pages, pins/references and pending GPU references.
- Use fixed-size pools/slabs for frequent unit, projectile, particle and job objects. Avoid heap allocation/free in the frame loop.
- Reject integer overflow, invalid dimensions, over-budget resources and pool exhaustion with a bounded error/fallback path. Never continue with partially initialized state.
- Reclaim GPU memory only after the relevant fence completes. A failed fence wait must be logged and treated as a fault; never free a texture still referenced by queued GPU work.

Acceptance:
- Zero out-of-memory errors, buffer overruns, double frees, use-after-free or invalid GPU references in the defined soak/stress suite.
- After warm-up, 100 map load/unload cycles must return transient memory and texture residency to within 1 MiB of the pre-cycle baseline.
- Across the 8-hour soak, retained memory growth after warm-up must be ≤1 MiB, excluding documented bounded caches; every cache has a fixed maximum and eviction counter.
- Largest-free-block headroom must be at least the size of the largest approved runtime allocation plus 25% before starting a mission.

## 7. Resource loading and file I/O

- No blocking storage read, decompression, image conversion or directory traversal on the render/presentation thread.
- Use bounded streaming reads, a small number of I/O workers, explicit request queues and per-frame upload budgets.
- Load map metadata first, then only the resources required by the selected map/mission and visible area. Keep a validated fallback to the original/base resource.
- Every read has a maximum size, checked offset/length arithmetic, timeout/cancellation policy and structured failure log.
- Do not wait indefinitely on disk, device enumeration or GPU fences. Loading screens show progress and support a safe failure/return path.
- Measure cold and warm load times separately for HDD and USB, including map selection, resource index, map decode, texture upload and transition completion.
- Target: no gameplay frame blocked by storage for >50 ms; P95 map transition ≤5 seconds on the reference HDD for the baseline mission. Report actual source bytes and cache state. The 5-second target is a project target and must be validated against the real source content.

## 8. Save/load reliability

Save/load is mandatory for the complete project, even though the first playable-slice milestone may initially use RAM-only sessions.

The persistent format must be versioned, endian-explicit, bounds-checked and independent of compiler struct padding. Include a header, payload length, schema version, build/content compatibility identifiers and checksum. Use two-slot or journaled writes so an interrupted write cannot destroy the last known-good save. Commit only after write, flush and read-back verification have succeeded.

Required tests:
- 1,000 deterministic save → clear runtime state → load → compare round-trip cycles; 100% exact recovery of all serialized test fields.
- 100% recovery of the previous known-good save when the newer slot is deliberately truncated or checksum-corrupted.
- Fault injection at every write/flush/commit boundary; after simulated power loss, at least one complete valid generation must remain.
- Unknown newer schema versions must be rejected safely without overwriting them.
- Record save size, write/read time, checksum time and error status. Saving must not block an active render/simulation frame for >50 ms; use a bounded background path or a pause/transition save phase.

No save system is considered complete from serialization unit tests alone; a physical Freeboot save/load round trip is required.

## 9. Audio

Audio is part of the complete Stronghold port. It may be implemented after the first playable mission loop, but it cannot be omitted from the final product.

- Use a native Xbox 360 audio path verified against the pinned toolchain and target kernel; do not assume a desktop Windows Miles Sound System dependency is available.
- Separate music, ambient/looping sounds, speech and effects into bounded voice pools with deterministic priority/voice-stealing rules.
- Decoding, mixing and streaming must not block simulation or presentation. Keep a bounded audio ring buffer and count underruns/overruns.
- Preserve event timing for construction, production, combat and UI feedback. Audio failure must not corrupt gameplay state.
- Profile CPU time, resident/streamed memory, voice count, underruns and latency under the large-battle scene.

## 10. Stability, soak and compatibility

| Test | Required result |
|---|---|
| Cold boot / first mission | Repeated clean launch and menu-to-mission transition |
| 30-minute loaded gameplay | Frame thresholds in section 2; zero >50 ms gameplay stalls |
| Large-battle tiers | All declared unit tiers tested; no simulation degradation |
| 100 map transitions | No crash, leak or stale GPU reference; transient memory returns within 1 MiB |
| Save/load round trip | 1,000/1,000 exact test-data restorations |
| Fault injection | Previous known-good save remains recoverable after every injected interruption |
| 8-hour soak | Zero crashes, deadlocks, memory corruption or unbounded memory growth |
| Resource fuzzing | ASAN/UBSAN host parsers plus malformed/truncated resource corpus; no out-of-bounds access |
| Console compatibility | Physical Freeboot/RGH/JTAG; record kernel, dashboard, console model, storage device, controller and XEX SHA-256 |

The soak log must include start/end timestamps, build and asset hashes, frame-time windows, memory high-water marks, allocation failures, I/O faults, GPU fence timeouts, save/load results and crash/watchdog/UART data.

## 11. Measurement instrumentation and CI changes

The existing `StrongholdFrameProfile` records per-window frame count, average, maximum and >50 ms stalls. Before the performance gate can close, extend it with a bounded fixed-size histogram or sample ring for P50/P95/P99 and counts above the specified thresholds; instrumentation must not allocate in the frame loop.

Every performance run must preserve:
- XEX SHA-256 and source commit;
- scenario/map ID, input seed, unit/building/projectile counts and camera path;
- console model, kernel/dashboard, Freeboot/RGH/JTAG environment and storage device;
- render/output resolution and scaler/interlace mode;
- frame-time distribution, CPU stage times, draw/texture metrics, memory peaks and I/O timings;
- raw log and reproducible result JSON.

Host tests and Xenia can catch regressions and verify deterministic logic. They cannot close physical hardware gates. The final performance PASS requires the same production XEX and legal user-owned base assets running on a physical Xbox 360.

## 12. Current implementation status — do not overstate

| Area | Current repository evidence | Status |
|---|---|---|
| 720p internal frame path | XSDK 720p renderer scaffold and display telemetry | Implemented in diagnostic renderer; not a full game |
| 1080p output scaling | XSDK display scaler path | Instrumented; physical output test pending |
| Frame timing | 1-second window average, max and >50 ms counter | Partial; percentiles/stress acceptance missing |
| Xenos allocation guard | 96 MiB texture ceiling, 64 KiB rounding | Partial; not full title memory tracking |
| Resource file reads | Bounded synchronous whole-file and sequential/random-access streams | Partial; no asynchronous streaming worker proven |
| Map/resource rendering | MAP preview and GM1 atlas diagnostics | Not a full map/world renderer |
| CPU job scheduler / six-thread distribution | No accepted six-thread gameplay scheduler recorded | Not implemented/verified |
| VMX128 optimization | No accepted physical benchmark recorded | Not implemented/verified |
| Large-battle simulation | No integrated full simulation benchmark | Not implemented |
| Audio | No runtime mixer/playback path in current title | Not implemented |
| Save/load | No persistent save subsystem in current title | Not implemented |
| Physical-console soak | No 8-hour console evidence | Not tested |

**Current verdict:** all targets in this document are acceptance requirements, not claims about the current build. Xenia preview PASS, SHBE decoder PASS or XEX2 build PASS cannot be substituted for a measured physical-console performance PASS.


## Owner reaffirmation — required performance outcomes (2026-12-05)

The owner has explicitly reaffirmed these project-wide targets. They are binding acceptance criteria for the complete Stronghold 2001 port, not optional optimization goals:

| Owner requirement | Measurable acceptance basis |
|---|---|
| 720p | 1280×720 progressive internal render target, measured separately from display output scaling |
| 60 FPS | 16,667 μs frame budget; section 2 rolling-window and P95/P99 thresholds must pass |
| No critical drops or hangs | Zero gameplay frames above 50,000 μs in the specified loaded-gameplay run; zero hangs/deadlocks |
| Large battles without gameplay degradation | All declared unit tiers and a maximum-density real campaign battle preserve simulation ticks, orders, AI, movement, combat and outcomes |
| No memory leaks or overflows | Zero invalid memory events; bounded pools; residency and fragmentation limits in section 6 |
| No transition hangs | 100 map load/unload cycles complete without hangs, crashes or stale GPU references and restore transient memory within 1 MiB |
| 100% save recovery | 1,000/1,000 exact round trips plus fault-injected recovery of the previous known-good save |
| Physical compatibility | Final production XEX is tested on physical Xbox 360 Freeboot/RGH/JTAG; Xenia is not a substitute |

The full test protocol and thresholds in the numbered sections below remain authoritative where they are more specific. No target is considered achieved until raw measurements and reproducible evidence from the defined physical-console tests are retained.
