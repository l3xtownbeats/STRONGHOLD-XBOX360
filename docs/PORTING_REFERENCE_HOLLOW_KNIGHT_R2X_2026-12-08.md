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
