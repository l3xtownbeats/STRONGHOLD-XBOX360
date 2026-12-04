# Stronghold 2001 — complete Xbox 360 product scope

**Authority:** final product requirements supplied by the project owner.  
**Target platform:** physical Xbox 360 Freeboot / RGH / JTAG.  
**Execution model:** a native PowerPC/Xenon XEX2 title using the Xenos GPU. This is a PC-to-console native port, not a Windows executable wrapper, streaming client, PC emulator, or asset viewer.

This document defines the complete product. A one-mission playable slice, Xenia preview, SHBE viewer, parser test, successful compiler run, or XEX2 package is an intermediate engineering milestone only. None reduces, replaces or closes the final product requirements below.

## 1. Final deliverables

1. Native `default.xex` for Xbox 360 PowerPC/Xenon, built from the ported/ported-and-reimplemented game code for the console toolchain.
2. Fully playable Stronghold (2001), not a graphics-only or one-mission demo.
3. All original campaigns.
4. All original missions and game modes, preserving their original rules and progression.
5. Complete Russian localization of menus, UI, game strings, campaign and mission text, notifications, resource/building/unit descriptions, help and other player-visible text; Cyrillic glyph coverage must be validated end-to-end. Localized voice assets are included where available and legally usable; missing original speech must not be silently represented as localized.
6. Complete Xbox 360 controller support for menus and gameplay, including camera, selection, orders, placement, combat and pause flows.
7. Persistent save/load for campaign progression and game state, with safe recovery after interrupted writes.
8. Stable operation on physical Xbox 360 Freeboot/RGH/JTAG hardware.
9. A real, structurally valid Games on Demand (GOD) package, built from verified metadata and accepted only after physical mount/launch and inner-XEX identity checks.
10. A separately deliverable XEX2 folder build for Freeboot/RGH/JTAG.
11. SHA-256 manifests, source/build provenance, reproducible build instructions, test evidence and technical documentation.

The XEX and GOD deliverables are separate packaging targets. A folder XEX build must not be mislabeled as GOD, and a ZIP/renamed XEX is not a GOD container.

## 2. Product-completion acceptance

The final product is accepted only when all of the following are demonstrated on a physical Xbox 360:

- Clean boot and launch of the native title from its documented XEX2 folder path.
- Complete access to all original campaigns, missions and modes, with mission transitions and terminal states working.
- Full end-to-end Russian UI/text coverage with no missing Cyrillic glyphs, mojibake, clipped strings or untranslated player-facing strings in the audited text catalog.
- Correct controller navigation and gameplay actions across the title.
- Save, process exit/reboot, reload and restoration of campaign/game state; all required recovery test cases pass.
- Long-session and high-load stability, without crashes, deadlocks, memory corruption, leaks, unbounded memory growth or GPU-use-after-free.
- A valid GOD package mounts on the intended dashboard and launches as a normal title. Extracting its inner XEX must produce a byte-identical file to the release XEX2 build (`cmp=0`).
- Every release file is covered by a verified SHA-256 manifest and matches its documented build/source revision.

Host tests, XEX compilation, static scans and Xenia Canary results are valuable development evidence but are not physical-console acceptance. No successful build or emulator preview may close a hardware gate.

## 3. Performance and stability target

The binding measurement matrix is [PERFORMANCE_ACCEPTANCE_XBOX360.md](PERFORMANCE_ACCEPTANCE_XBOX360.md). Core targets include:

| Area | Final target |
|---|---|
| Internal rendering | 1280×720 progressive; output scaler may produce 1920×1080 where the console/display configuration supports it |
| Frame rate | 60 FPS target; 16,667 μs frame budget |
| Sustained loaded gameplay | Every rolling 1-second window averages at least 59.0 FPS |
| Frame pacing | P95 ≤16,667 μs; P99 ≤20,833 μs |
| Critical gameplay stalls | Zero frames >50,000 μs over the defined loaded-gameplay run |
| Large battles | Deterministic 128/256/512/1,024-unit tiers plus a maximum-density real campaign scenario, without skipped simulation work or degraded gameplay outcomes |
| Memory | Bounded pools, checked allocations, zero overflows/corruption, stable post-warm-up residency and documented high-water marks |
| Map transitions | 100 repeatable load/unload cycles without crashes, leaks or stale GPU references; transient memory returns within the profile's tolerance |
| Save recovery | 1,000 deterministic save/clear/load/compare cycles, 100% exact field restoration; fault-injected previous-save recovery |
| Long-term stability | 8-hour physical-console soak with zero crashes, deadlocks, memory corruption or unbounded growth |
| Platform | Physical Xbox 360 Freeboot/RGH/JTAG, with model, kernel/dashboard, storage, controller and build SHA recorded |

60 FPS and stability are goals that require instrumented physical-console proof. They are not inferred from target settings or brief preview runs.

## 4. Xbox 360 architecture and optimization

Design and profile against the actual console:

- Xenon: three physical PowerPC cores and six hardware threads (SMT siblings, not six independent cores). Work distribution must measure contention and leave system/kernel headroom.
- VMX128: vectorize only suitable workloads after scalar-vs-vector correctness and measured physical-console improvement; retain scalar fallbacks.
- Xenos: tile/batch sprites and terrain, reduce redundant state switches, cull invisible work and track actual tiled texture allocation sizes.
- eDRAM: budget color/depth/stencil/resolve surfaces against the 10 MiB eDRAM capacity; never treat eDRAM as extra system heap.
- Shared RAM: use measured title-available memory rather than assuming the full 512 MiB is available. Use pools/slabs, bounded queues, explicit ownership and controlled fragmentation.
- Streaming: asynchronous bounded reads and decode/upload queues; no unbounded storage waits on the render/simulation path.
- Pathfinding and AI: reusable workspaces, bounded/coalesced searches, deterministic tie-breaking and no uncontrolled per-unit full-map searches each frame.
- Audio: native Xbox 360 audio backend, bounded voices/ring buffers, no simulation/presentation stalls.
- Saves: versioned endian-explicit schema, checksums, atomic/two-slot or journaled commit, read-back verification and fault injection.

## 5. HD and high-resolution asset policy

HD is a quality improvement to the game itself, not a replacement for gameplay implementation.

- Preserve original PC assets as the base/fallback tier and keep all source archives immutable.
- Keep best available high-resolution sources in the private source/bake pipeline. Never overwrite original assets with resized copies.
- Use a manifest-driven optional HD overlay with normalized resource paths, dimensions, format, SHA-256, provenance and exact base fallback.
- For game-world art, preserve sprite frames, animation sequences, direction, pivots, alpha, multipart building layers, tile geometry and UV metadata. A Help illustration, splash screen, static campaign map, victory picture or contact sheet is not a substitute for the original gameplay sprite/terrain resource.
- Use mipmaps/texture compression/atlases only when the format preserves source semantics and their Xenos memory/quality trade-offs are measured.
- Keep base 720p gameplay sharp and legible while higher-resolution artwork provides extra detail where the display path benefits. Do not upscale low-resolution art and call it HD.
- Stronghold HD/DE assets are proprietary game content. User-local, lawful source use is distinct from public redistribution. Do not commit or publish copyrighted payloads in the public repository/releases unless a redistribution license explicitly permits it. Prefer documented open-source tools and contributor-created or explicitly licensed replacement art for public release.

## 6. Russian localization acceptance

Build a complete localization inventory from all original string containers and player-visible resource text. Validate:

- Every string is extracted and assigned a stable source ID/resource path.
- Russian translation coverage, plural/format placeholders and contextual consistency.
- Font atlas/glyph coverage for every used Cyrillic character, including Ё/ё, punctuation and symbols.
- Text layout at 720p: no clipping, overlap, truncated buttons, invalid wrapping or unreadable scaling.
- Controller focus/navigation labels, mission briefings, objectives, notifications, tooltips, save names and error messages.
- Regression screenshots/captures and machine-readable untranslated/missing-glyph reports.

## 7. Milestones — staging without reducing final scope

The one-mission vertical slice is an early proof milestone, not the final product release definition:

1. **Native shell and resource catalog:** pinned XSDK build, physical-console boot, input, robust readers and complete resource/string inventory.
2. **World renderer:** correct MAP→GM1/TGX/resource resolution, terrain, decoration, building layers, sprites, units, effects and UI.
3. **One-mission gameplay vertical slice:** menu, pause, economy, construction, workers, units, orders, combat, waves and victory/defeat, accepted on physical console. This proves the core loop only.
4. **Full game systems:** complete AI, all mission scripts, remaining campaigns/missions, all original modes, audio, full UI and all other original behaviors.
5. **Russian localization:** full source-string inventory, translated UI/game text, fonts/glyph validation and visual review.
6. **Persistence:** reliable campaign and game save/load, interruption recovery and physical-console round trips.
7. **Performance/stability:** full-map and large-battle profiles, memory/streaming/transition tests, frame-time percentiles and 8-hour soak on hardware.
8. **XEX2 release:** reproducible native folder package with manifest, documentation and physical first-boot/play acceptance.
9. **GOD release:** verified real GOD format, clean-console mount/launch, inner XEX `cmp=0`, hash manifest and repeatable packaging.
10. **HD quality completion:** optional high-resolution gameplay overlays with provenance, base fallback, full game regression and hardware performance acceptance.

Milestones may be developed in parallel where dependencies permit, but no later requirement is dropped merely because an earlier vertical slice passed.

## 8. Evidence ledger

Each milestone/gate must identify the exact source commit, toolchain revision, XEX SHA-256, asset-manifest SHA-256, scenario/mission ID, hardware setup, raw log/report and test result. Use `PASS` only when the defined evidence exists. Use `PENDING`, `BLOCKED` or `NOT TESTED` otherwise.

The authoritative hardware and performance checklist remains [FIRST_BOOT_ACCEPTANCE.md](../FIRST_BOOT_ACCEPTANCE.md) and [PERFORMANCE_ACCEPTANCE_XBOX360.md](PERFORMANCE_ACCEPTANCE_XBOX360.md). GOD remains gated by [M-GOD_MILESTONE.md](../M-GOD_MILESTONE.md).


## Owner reaffirmation — binding target (2026-12-05)

The owner has reaffirmed that the product is the complete native PC-to-Xbox 360 port of **Stronghold 2001**, fully localized in Russian. The eleven deliverables and the physical-console completion rule in this document remain mandatory and unchanged. “Stronghold” in this project scope continues to mean the original 2001 game, including every original campaign, mission and mode.

The binding performance requirements are the targets in [PERFORMANCE_ACCEPTANCE_XBOX360.md](PERFORMANCE_ACCEPTANCE_XBOX360.md): 1280×720 internal rendering, 60 FPS target, no critical gameplay stalls or hangs, large battles without gameplay degradation, bounded memory with no leaks/overruns, reliable transitions, 100% exact restoration of valid save test data, and acceptance on physical Xbox 360 Freeboot/RGH/JTAG hardware.

A milestone or intermediate build cannot waive any final requirement. In particular, compilation, CI, Xenia execution, a map preview, one mission, or a package that merely has the correct file extension does not constitute product acceptance.
