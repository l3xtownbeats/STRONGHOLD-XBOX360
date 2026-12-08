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


## Owner-approved delivery order

This order supersedes any temptation to optimize or polish a diagnostic-only slice ahead of the game runtime.

### P0 — Executable game runtime
- Keep the pinned xSDK XEX toolchain as the console build path.
- Finish the PE32 bootstrap contract, image mapping, import audit/binding and required Win32 HLE semantics.
- Load only the original, hash-verified Stronghold HD executable and data from an explicit runtime root.
- Close the entry-point execution gap with source-backed lifted/recompiled entry code. Do not dispatch raw x86 bytes or install fake-success imports.
- Gate: the original HD executable reaches a verified, repeatable native guest-runtime milestone. Until then, the current title remains a renderer/runtime scaffold.

### P1 — Real game world
- Load the actual Mission 1 MAP through the production file adapter and validated MAP decoder.
- Resolve real GM1/TGX resources and texture dependencies from the HD edition only.
- Build the isometric world renderer, camera and object/resource registry.
- Gate: named real Mission 1 scene, with original terrain and at least one real object, rendered from runtime-loaded source assets. A preview image alone does not close this gate.

### P2 — Game simulation
- Implement/restore unit state, economy, construction, enemy behavior, pathfinding and save/load.
- Prefer source-backed algorithms and deterministic fixed-step updates. Keep host tests separate from runtime proof.
- Gate: a repeatable playable Mission 1 loop with state persistence; no synthetic fixture units presented as real game content.

### P3 — Gamepad and Russian UX
- Bind pointer/hit-testing, selection, groups, contextual orders, build placement and menus to the real world/simulation.
- Complete Russian labels, costs, disabled reasons, prompts and mission text.
- Gate: controller-only play through the real mission loop, not an input overlay or diagnostic cursor.

### P4 — Performance
- 1280x720 is the required baseline target; 1920x1080 is an experiment.
- 60 FPS is a measured target. Capture frame-time percentiles and worst-case scenes.
- Track memory residency/peaks, map/asset load times, draw submission, pathfinding and simulation costs.
- Do not cap units, objects or source assets without a measured bottleneck.

### P5 — Release acceptance
- Validate the complete campaign and save/load behavior, Russian localization, controller-only UX and error recovery.
- Test on Xenia for diagnostics and separately on a physical Xbox 360 RGH/JTAG.
- Verify Aurora launch and install layouts on both HDD and USB.
- Release only after the physical-console matrix passes.

## Additional Xbox 360 port references to evaluate

These projects are engineering references, not drop-in dependencies. Their assets, private data, and unrelated game logic are not copied.

| Project | Transferable practice | Stronghold evaluation |
|---|---|---|
| Dougie — Cuphead360 | Automated conversion/staging pipeline, source-game executable as input, repeatable XEX build | Study deterministic extraction, manifests, conversion reports and runtime data layout |
| Dougie — Balatro360 | xSDK + Vulkan4Xenon application architecture | Build a small renderer parity/performance spike before considering backend adoption |
| Shipyard / 3Shipsty | Reusable console platform layer; game-specific code separated from platform services | Compare input, audio, storage, rendering and packaging boundaries; do not import the N64/Fast3D renderer |
| SwanStation Xenon | PPC recompiler, audio, persistent saves, controller integration on xSDK | Study recompiler dispatch, save durability, controller state and memory strategy; emulator workload differs from Stronghold |
| Starship Xenon | Asset extraction/build pipeline and on-console generated data | Study offline/console asset preparation and validation; no game engine reuse assumed |
| MKart360 | Native Xbox 360 port of a decompilation with generated assets and hardware-specific multiplayer/input work | Study decompilation integration, reproducible asset preparation and controller tuning |
| RSDKv5 Decompilation | Engine/source separation, platform backends, asset/mod loading and build discipline | Use only as an architecture reference; its engine and license are not a Stronghold dependency |

Upstream references:
- Cuphead360: https://github.com/dougieprishpreed/cuphead360
- Balatro360: https://github.com/dougieprishpreed/balatro360
- Shipyard: https://github.com/becaring/Shipyard
- 3Shipsty: https://github.com/becaring/3Shipsty
- SwanStation Xenon: https://github.com/xenosworks/swanstation-xenon
- Starship Xenon: https://github.com/xenosworks/starship-xenon
- MKart360: https://github.com/sirdankz/MKart360
- RSDKv5 Decompilation: https://github.com/RSDKModding/RSDKv5-Decompilation
- Vulkan4Xenon: https://github.com/xenosworks/vulkan4xenon

## Current execution facts — 2026-12-08

- The production XEX is built with pinned xSDK, not Microsoft's XDK.
- PE32 image mapping, import resolution/audit, HLE registry/runtime, guest memory and a recompiler dispatch framework exist in source.
- The PE32 bootstrap is linked into the XEX but the original Stronghold.exe entry point is not yet dispatched: the entry-point lift and complete import/SEH contract are not closed.
- The main title loads Russian text resources and the exact Mission 1 MAP path for a native preview/world-data path. This is not yet the original game's full executable runtime or playable Mission 1.
- The current gamepad action path still passes zero selected units; gameplay host integration remains open.
- The staged public asset package intentionally excludes Stronghold.exe. Original executable handling remains a separate, hash-verified input and must not be silently bundled into the public asset stage.
- Vulkan4Xenon/xost, SDL-xenon, FAudio-xenon and ImGui-xenon remain isolated candidates. No claim is made that any of them has been integrated into the production renderer or gameplay runtime.


## Architecture decision — selected implementation, not a technology shopping list

**Decision: keep the current pinned xSDK + native Xenos GPU path as the only production target. Do not migrate the game to Vulkan4Xenon, another engine, or a new SDK.** Stronghold HD is a DirectDraw/legacy DirectX-era 2D/isometric game. The repository already has an xSDK XEX build, an Xenos renderer, a DirectDraw HLE adapter, PE32 mapping, a bounded guest-memory model, an x86 CPU state, a function dispatcher, and address-locked lifts. Replacing those foundations would add risk without solving the largest blocker: executing enough of the original Stronghold program correctly.

### 1. CPU/runtime: hybrid static recompilation + precise HLE

- Keep the original, hash-pinned Stronghold HD PE32 as the source of truth.
- Use the pinned pcrecomp analysis/lifting toolchain to recover functions and produce auditable native PPC C lifts. Keep guest x86 register/flag state and bounded guest memory where the original ABI requires them.
- Route lifted calls through the existing guest-VA dispatcher. Grow the lift set by dependency closure from the real PE entry point and the first startup/mission path; do not randomly lift isolated functions.
- Implement Win32/DirectDraw/Miles/Bink contracts only where the exact executable's import/call evidence requires them. Unsupported imports must fail loudly; no fake-success DLLs or no-op exception handlers.
- Keep a bounded instruction interpreter only as a separately measured fallback if a required function cannot be lifted safely. Do not make a full x86 interpreter the primary execution strategy on Xenon.
- Differential-test each lifted function against the original executable on a host reference harness, including registers, EFLAGS, guest memory writes, stack cleanup, and faults.
- Gate: a reproducible entry-point-to-first-window/startup path, followed by a real Mission 1 startup trace. PE mapping or an isolated leaf test does not close this gate.

### 2. Graphics: direct xSDK/Xenos renderer is production

- Keep the existing direct Xenos path and xsdk/gpu.h as the production renderer. The current terrain/image pipeline already uses this API.
- Complete the DirectDraw surface contract against observed Stronghold calls: primary/back surfaces, lock/unlock, blit/stretch/colour-key/palette behavior as required by the executable, then present through the Xenos renderer.
- Convert/cache source TGX/GM1/SHBE resources offline where profiling and format analysis justify it; preserve original asset data and record source/output hashes.
- Build the real Mission 1 scene and camera through the current MAP/GM1 pipeline; do not substitute a baked startup screen for a live scene.

### 3. Vulkan4Xenon: optional isolated spike only

Vulkan4Xenon is a real, increasingly capable Vulkan 1.0 subset on xSDK, with public console test and benchmark evidence. It is not automatically the best renderer for this project. Stronghold's current renderer is already direct Xenos, and the original game uses legacy DirectDraw/DirectX-era behavior. A Vulkan port would introduce another abstraction and shader/resource translation layer before the runtime is playable.

Only run a bounded Vulkan4Xenon spike if it answers a concrete question (for example, texture/blend parity or draw batching) and compare it against the current backend on the same real scene. Promote it only if measured parity, frame time, memory, and implementation cost are better. No production migration is authorized by this plan.

### 4. Libraries: adopt selectively

- SDL-xenon: use as the controller/input adapter if the current SDL-xenon build is retained and a K4-to-production integration test proves no regression. Keep semantic RTS actions independent of SDL.
- FAudio-xenon: not a Miles Sound System replacement. First inventory Stronghold's Miles imports/call sites; then implement a Miles-compatible adapter over an audio backend only for proven required behavior. FAudio is a candidate backend, not a DLL drop-in.
- ImGui-xenon: diagnostics/profiling builds only; exclude from the retail runtime unless a measured need justifies it.
- xost: use offline shader compilation for the current Xenos renderer; this is already the native toolchain direction. Keep shader sources and generated binaries reproducible.
- Aurora packaging: use the existing HDD/USB folder-stage and manifest checks; test launch under Aurora on hardware.

### 5. What the modern ports actually teach us

Cuphead360 is a useful proof of a different approach: it compiles the game's original code ahead of time after rewriting the Unity engine in C#, and converts assets from the owner's installed copy. That does not mean its pipeline can directly execute Stronghold's x86 PE32. The transferable lesson is deterministic per-owner asset conversion and ahead-of-time native code, not copying its engine/runtime wholesale.

The xSDK upstream documents a native retail-kernel XEX toolchain and direct Xenos GPU API. Vulkan4Xenon is a separate Vulkan subset built on that GPU layer. These are complementary options, not a requirement to use Vulkan for every game.

### 6. Immediate critical path

1. Produce a complete, hash-pinned PE entry/import/function inventory and classify every reachable startup dependency.
2. Close the entry-point execution bridge using a small, testable lifted-function dependency chain; wire only proven HLE imports.
3. Run the exact original PE32 under the guest CPU/dispatcher on the host reference harness; capture first startup trace and compare it to expected x86 behavior.
4. Wire the first real DirectDraw primary/back surface operations to the existing Xenos present path.
5. Boot through the actual Stronghold startup sequence and load Mission 1 assets from the runtime root.
6. Only then integrate gameplay simulation and controller semantic actions.
7. Profile on physical RGH/JTAG hardware; tune 720p/60 target from frame-time and memory evidence.

**Do not spend the next milestone on a Vulkan migration, extra UI polish, synthetic units, or speculative micro-optimizations. The bottleneck is the missing original-game execution path.**
