# Xbox 360 porting technology adoption plan — Stronghold HD

Date: 2026-12-08
Target branch: integration/gamepad-native-v6
Baseline inspected: 8d45a9393d7cdca6cc12a3fad2c56c0c677dce71

## Decision

Use the strongest transferable practices and tools from modern Xbox 360 ports, but do not replace the current runtime wholesale. The project already builds its native Xenon/XEX title with the pinned xSDK toolchain, alongside PE32/HLE work, MAP/GM1/TGX investigation and an active gamepad input layer. xSDK is therefore the current production toolchain, not a future migration target. Preserve it as the baseline while evaluating optional ecosystem components (Vulkan4Xenon, xost, SDL-xenon, FAudio) in isolated probes.

No external project's private code, assets, undocumented internals, or unverified performance claims are assumed.

## Evidence-based ecosystem findings

### xSDK

The public xenosworks/xsdk project describes a from-scratch homebrew SDK targeting the retail kernel and Aurora-launched RGH/JTAG titles. It includes a PowerPC toolchain, XEX packaging, kernel/XAM imports, threads, files, saves, sockets, audio, text, controller-facing UI support, direct Xenos GPU command submission, hardware probes, logs and samples.

Reference: https://github.com/xenosworks/xsdk/

Important project caveat: xSDK is a distinct homebrew target/runtime, not a drop-in replacement for Microsoft's XDK. Its APIs, linker/startup model, import set, file semantics, GPU layer and build pipeline must be evaluated against Stronghold's existing XDK code before adoption.

### Vulkan4Xenon and xost

vulkan4xenon is a partial Vulkan 1.0 subset on xSDK's GPU layer. Its repository describes offline shader conversion/bundling via glslang and xost, a shader cache, test titles, GPU benchmarks and an explicitly incomplete support matrix.

References:
- https://github.com/xenosworks/vulkan4xenon
- https://github.com/xenosworks/xsdk

Decision: evaluate as a renderer backend candidate only after a minimal Xenos capability probe and a Stronghold-specific terrain/sprite benchmark. Do not assume full Vulkan 1.0, Direct3D 9, compute shader, or feature parity. Keep the existing renderer path until image parity and hardware results prove the alternative.

### SDL-xenon and FAudio-xenon

The xSDK ecosystem lists SDL 3 support for controller input, paths, threads, timers and audio integration, and FAudio for XAudio2-shaped audio services. SDL's video/render/GPU path is not a substitute for the Xenos renderer.

Decision: consider SDL input/timer/thread abstractions only if they reduce maintenance and can coexist with the current XDK input/runtime. Consider FAudio only after the actual Stronghold audio middleware/import contract is identified. Do not replace Miles or claim compatibility by API name alone.

### Other native-port patterns

Reusable lessons from native ports and reimplementations:
- keep upstream game logic/data formats separate from platform backends;
- use narrow platform interfaces for filesystem, timing, threads, input, audio and graphics;
- automate deterministic asset extraction/conversion and retain source/output hashes;
- build small end-to-end vertical slices before broad subsystem expansion;
- use offline shader/resource baking when runtime CPU or memory budgets require it;
- record hardware measurements and distinguish them from emulator/host results;
- use Xenia for smoke/crash diagnosis, not physical-console performance claims.

### R2X / Hollow Knight

Public reports describe automated asset organization, a custom 2D rendering path and incremental gameplay reimplementation, with acknowledged remaining logic/visual issues and performance hotspots. The private implementation is not publicly auditable.

Reference:
https://www.reddit.com/r/u_Prize-Beginning8013/comments/1xed6zg/i_ported_the_entirety_of_hollow_knight_to_the_360/

Decision: transfer the engineering workflow and content-coverage discipline only. Do not copy its 2D renderer into an isometric RTS.

## Current Stronghold baseline and explicit gaps

The active gamepad design document and runtime source were inspected at the baseline commit.

Confirmed in source/design:
- production layout uses left stick for pointer and right stick for camera;
- R3 precision pointer speed and RB camera fast-pan are wired in the input loop;
- L3 is routed as camera recenter;
- command routing is semantic rather than directly exposing raw pad buttons.

Explicit integration gap:
- the active call to stronghold_pad_commands_update passes selected_units = 0;
- no live RTS selection/command host is attached at that call site;
- selection, building placement, order dispatch and radial rendering are not end-to-end gameplay features yet.

Do not mark controller support complete until semantic actions mutate the actual simulation and pass mission-level hardware acceptance.

## Adoption matrix

| Technology / practice | Decision | Required proof before adoption |
|---|---|---|
| Pinned xSDK/XEX build | Keep production baseline | Continue Gate-A and runtime regression |
| xSDK ecosystem extensions | Isolated evaluation only | Compare optional graphics/audio/input components against the current xSDK runtime and launch on RGH/JTAG |
| Vulkan4Xenon | Renderer research spike | Xenos feature matrix, MAP/GM1 scene, image parity, GPU/frame-time and memory capture on hardware |
| xost shader pipeline | Evaluate with Vulkan4Xenon | Deterministic shader bake, output hashes, visual golden tests |
| SDL-xenon | Optional input/platform adapter | Compare controller latency, button mapping, timers and thread behavior with current XDK |
| FAudio-xenon | Conditional audio backend | Identify original Miles usage and implement/test an explicit compatibility boundary |
| ImGui-xenon | Developer diagnostics only | Verify memory footprint and controller navigation; exclude from retail UI unless justified |
| Automated asset pipeline | Adopt | Full source manifest, provenance, conversion reports and reproducible output hashes |
| R2X incremental workflow | Adopt practices | Vertical gameplay slice and per-feature acceptance gates |
| Xenia | Diagnostic only | Never substitute for physical-console performance/hardware acceptance |

## Implementation sequence

### P0 — Freeze and audit the baseline
1. Pin source archives and SHA-256 manifests.
2. Keep Stronghold HD and Stronghold 2001 trees isolated.
3. Produce a machine-readable inventory with states: discovered, parsed, converted, runtime-loaded, rendered, gameplay-validated.
4. Ensure each CI run reports the exact commit and artifacts.

### P1 — Complete the smallest real gameplay slice on the current runtime
1. Stage the actual Mission 1 assets in the exact runtime directory expected by XEX.
2. Load Mission 1 through the production file adapter and MAP decoder.
3. Load representative GM1/TGX assets through production decoders.
4. Render terrain and at least one real object in the production renderer.
5. Connect cursor hit-testing to a real object registry.
6. Select one real unit/building and dispatch one real order into a simulation update.
7. Save/load that state and verify determinism.

### P2 — Establish platform interfaces
Keep platform APIs behind narrow interfaces:
- file and directory operations;
- monotonic timer/fixed-step clock;
- worker threads/synchronization;
- controller input;
- audio;
- graphics resource creation/submission;
- logging and crash reporting.

This enables xSDK or SDL experiments without rewriting game logic.

### P3 — xSDK ecosystem compatibility spike
1. Keep the currently pinned xSDK revision and XEX build as the production baseline.
2. Build isolated probes for Vulkan4Xenon/xost, SDL-xenon and FAudio-xenon; do not rebuild the game around them yet.
3. Record unsupported APIs, shader formats, linker/runtime assumptions and memory behavior.
4. Build a small Xenos terrain/sprite test scene with the candidate graphics path.
5. Compare image parity, frame pacing and memory against the current Xenos renderer on physical hardware.
6. Adopt an extension only if it materially reduces risk or improves capability without breaking the current runtime.

### P4 — Gameplay and controller integration
- persistent screen-space cursor with bounds and target-snap hysteresis;
- click selection and explicit drag-select state machine;
- selected-object registry and group membership;
- context-sensitive move/gather/attack/interact;
- radial construction/recruit/research menus;
- placement preview and atomic resource transaction;
- deterministic fixed-step simulation;
- Russian UI labels, costs, disabled reasons and button hints.

### P5 — Performance and release
Track per named scene:
- CPU time by subsystem;
- GPU time and frame pacing;
- resident and peak memory;
- texture/asset residency and decode time;
- pathfinding and simulation worst cases;
- map load and save/load times.

720p is the first visual target. 1080p and 60 FPS remain measured stretch goals, not promises. Xenia is smoke/debug only. Release acceptance requires physical RGH/JTAG testing, complete mission loop, Russian UI, controller-only play, save/load, and verified Aurora HDD/USB layout.

## Release truth rules

- A successful host test proves only host behavior.
- A successful XEX link proves only that an XEX artifact was produced.
- Xenia boot proves only the tested boot path.
- Parser success does not prove runtime loading or rendering.
- Rendering one scene does not prove gameplay.
- A controller input test does not prove that game actions reach simulation.
- No final release claim without physical Xbox 360 RGH/JTAG acceptance.

## Immediate next engineering task

Implement the vertical slice bridge: real asset runtime path -> MAP/GM1 production loader -> world object registry -> cursor hit-test -> selected object -> one simulation command. In parallel, create an isolated xSDK compatibility probe. Do not migrate the production branch to xSDK/Vulkan4Xenon until that probe yields reproducible evidence.


## Performance philosophy — Stronghold is not a GTA V workload

Stronghold HD is an older 2D/isometric RTS, not an open-world 3D game. It should not be treated as if it needs GTA V-class rendering or simulation budgets. Xbox 360 already shipped GTA V; that is useful context for platform capability, but not a direct benchmark because the engines, workloads and content are different.

- Preserve original visual fidelity and gameplay content by default; do not impose arbitrary unit, object, texture or resolution caps.
- 1280x720 at 60 FPS is the primary target, subject to physical-console measurements.
- 1920x1080 is an optional measured target, not a reason to compromise 720p stability.
- Optimize only demonstrated bottlenecks: large unit counts, pathfinding bursts, map transitions, texture residency, draw submission, alpha overdraw, and long-session memory growth.
- Batch and cache where profiling proves a benefit; do not add complexity or reduce content speculatively.
- Record frame-time percentiles and worst-case scenes on real hardware. Average FPS alone is insufficient.
