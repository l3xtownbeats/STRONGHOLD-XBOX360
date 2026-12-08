# Porting reference: Hollow Knight Xbox 360 test build (xRelay / R2X)

Date: 2026-12-08

## Purpose

Use the publicly described Hollow Knight Xbox 360 test port as an engineering reference for the Stronghold HD Xbox 360 project. This is a lessons-learned reference, not a dependency and not evidence that Stronghold is already playable.

## What the public reports say

The developer's Reddit post describes a small-team effort that brought a broad portion of Hollow Knight, including DLC, to Xbox 360 and packaged the test build at a little over 3 GB. The developer explicitly notes remaining logic and visual bugs deeper into the game and asks the community to help test less-travelled areas.

In follow-up discussion, the developer describes an automated workflow: extracting/organizing assets, implementing a simple 2D renderer without relying on XDK, and progressively translating/reimplementing game logic with AI-assisted coding plus substantial tuning to match the original feel. Community comments report smooth performance in most scenes, with heavier particle scenes (including Colosseum/boss encounters) still needing optimization; loading/boot times were longer, and uncompressed textures were a deliberate visual-quality trade-off.

These are developer/community statements, not independently reproduced benchmarks or a public source-code audit. Do not assume the private test build's exact renderer, memory layout, APIs, or toolchain.

References:
- Developer post: https://www.reddit.com/r/u_Prize-Beginning8013/comments/1xed6zg/i_ported_the_entirety_of_hollow_knight_to_the_360/
- Technical discussion: https://www.reddit.com/r/360hacks/comments/1x4w6kk/no_plans_to_port_hollow_knight_to_the_360/
- Test-build overview: https://www.youtube.com/watch?v=2rvohutPjMk

## Lessons to apply to Stronghold HD

1. **Automate asset preparation, keep provenance.** Build repeatable extraction/staging/conversion tools; preserve source hashes; emit a manifest and per-asset diagnostics. Never silently mix Stronghold HD and Stronghold 2001 data.
2. **Build the smallest real runtime slice first.** Prove boot -> menu -> load one real map -> render terrain -> select one unit -> issue one order -> save/load. Expand only after each slice passes.
3. **Reimplement behavior deliberately, not just file loading.** The reference emphasizes that matching game feel required iterative tuning. For Stronghold this means deterministic simulation ticks, economy/building rules, unit movement/pathfinding, combat, and mission scripting—not merely drawing assets.
4. **Treat rendering as a fidelity and performance contract.** Validate camera, terrain, sprites/meshes, alpha, palette/texture formats, depth/order, and UI independently. Profile worst-case scenes and particle/effect bursts, not only an empty map or title screen.
5. **Use a performance budget from the beginning.** Track CPU time, GPU time, RAM, VRAM/texture residency, asset decode cost, frame pacing, and load time. Test 30/60 FPS targets on actual Xenon/Xenos constraints; do not infer performance from Xenia or host tests.
6. **Make content coverage measurable.** Generate a manifest of every map, GM1/TGX, TEX/MLB, UI asset, sound, and mission/script resource; classify each as parsed, converted, loaded, rendered, and gameplay-validated. A booting XEX is not a gameplay milestone.
7. **Run systematic regression passes.** Cover all missions, transitions, UI states, save/load, long sessions, edge cases, and high-effect scenes. Record known issues rather than hiding them behind a clean demo clip.
8. **Separate visual quality from load/performance trade-offs.** Preserve originals first; only introduce compression, downscaling, or streaming after measuring memory, bandwidth, load time, and visual impact.

## Stronghold-specific implementation decisions

- Keep the current native Xbox 360 C/C++ runtime and existing MAP/GM1/TGX investigation. Hollow Knight's 2D renderer is not a drop-in replacement for Stronghold's isometric RTS renderer.
- Continue using the actual Stronghold HD source assets with byte-preserving staging and SHA-256 manifests. No borrowed Hollow Knight assets or code.
- Prioritize a vertical gameplay slice: verified map load, terrain render, cursor hit-test, unit/building selection, contextual command, and simulation update.
- Add a repeatable content-coverage report and worst-case profiling gates to CI. Do not label parser-only or preview-only assets as runtime-ready.
- Keep Xenia as a diagnostic layer and require physical RGH/JTAG hardware validation before claiming a console release.

## Acceptance gates

A milestone is complete only when its evidence is recorded:
- **Asset gate:** source hash + parser/converter result + output hash.
- **Runtime gate:** the real XEX loads the asset from the staged runtime tree.
- **Render gate:** captured frame or deterministic render assertion proves it is visible and correctly composed.
- **Gameplay gate:** input changes actual simulation state and the expected game rule is observed.
- **Performance gate:** measured frame pacing, memory use, and load time under a named test scene.
- **Hardware gate:** same scenario verified on physical Xbox 360 RGH/JTAG.

## Important limitation

The Hollow Knight test port appears to be a separate, privately distributed project. Its public descriptions do not expose enough implementation detail to copy its code or verify its exact architecture. We will transfer the repeatable engineering practices and test discipline, not undocumented internals.


## R2X follow-up: Cuphead and evidence boundaries

A November 2026 community thread identifies xRelay (R2X), the Hollow Knight port author, as also working on a Cuphead Xbox 360 port. The discussion mentions a near-full-speed build and a 60 FPS target, but does not publish source code, a technical design, measured frame-time data, a complete compatibility matrix, or a reproducible build recipe. Treat this as a reported in-progress effort, not a verified release or a source of implementation details.

Do not conflate that private R2X effort with the separate public `cuphead360` repository by another developer. That repository documents a distinct Unity/C# rewrite and ahead-of-time native build pipeline; it is useful as a general ecosystem example, but it is not evidence of R2X's implementation.

Additional public reference:
- R2X Cuphead discussion: https://www.reddit.com/r/360hacks/comments/1xnz9go/cuphead_on_xbox_360/

## Expanded transfer plan (Stronghold HD)

Apply the strongest transferable practices, without importing an unrelated game's engine:

- **Automation first:** one deterministic command chain for source audit, extraction, asset conversion, staging, build, and packaging; every stage emits machine-readable results and hashes.
- **No false progress states:** distinguish discovered, parsed, converted, runtime-loaded, rendered, interactively exercised, and hardware-verified assets/features.
- **Incremental compatibility:** pin the exact source version and archive hashes; reject unknown source revisions instead of silently attempting a build.
- **Small vertical slices:** prioritize a complete playable loop over broad but disconnected subsystems. For Stronghold: boot -> menu -> mission/map load -> terrain and objects -> select -> command -> simulation -> save/load.
- **Measure worst cases:** large GM1/TGX scenes, many sprites, alpha-heavy overlays, unit groups, pathfinding peaks, combat/effects, long sessions, and repeated map transitions.
- **Preserve runtime observability:** write structured logs beside the XEX; include stage, asset path, decoder result, timings, memory high-water marks, and last gameplay state. Keep logs useful without requiring a debugger.
- **Test content breadth:** enumerate every mission and asset family; use representative golden fixtures plus full-corpus audits. A clean demo scene is not a coverage claim.
- **Keep hardware gates mandatory:** host tests prove deterministic logic and parser behavior; Xenia helps diagnose startup/runtime compatibility; only physical RGH/JTAG testing proves the actual target.
- **Keep scope honest:** do not transplant Unity or a 2D renderer into Stronghold. Preserve Stronghold's own simulation, isometric camera, MAP/GM1/TGX formats, and original game rules.

## Immediate Stronghold execution priority

1. Restore Fast Track host-test green by compiling `test_asset_probe.c` with its own test filesystem adapter only. The test file already defines the `stronghold_platform_*` symbols; linking the separate `platform_file_host.c` adapter into the same executable creates duplicate definitions.
2. Re-run the exact CI workflow and inspect every job, not just the smoke job.
3. After host tests pass, require XEX2 build and exact-XEX Xenia run to finish; do not treat an XEX artifact or Xenia title-start as playable gameplay.
4. Continue the real-map vertical slice and add evidence for pointer hit-testing, selection, orders, simulation, and save/load.
