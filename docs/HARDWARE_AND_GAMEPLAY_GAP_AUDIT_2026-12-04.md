# Stronghold Xbox 360 — hardware and gameplay gap audit
Date: 2026-12-04
Audit branch: `audit/hardware-gameplay-gap-2026-12-04`
Base commit: `3b55841807231756b48300f5f056792bac8e77a2`
Repository: `l3xtownbeats/STRONGHOLD-XBOX360`

## Executive status

The repository contains a real native Xbox 360/Xenos renderer and XEX2 diagnostic scaffold, MAP/GM1 readers, SHBE image loading, input primitives, and several isolated gameplay-support modules. It does **not** yet contain a complete, integrated Stronghold 2001 game loop. The project is therefore at the native runtime / original-map preview stage, not at a playable-game or release stage.

The final product objective remains the owner's full specification: a native Xenon/PowerPC Stronghold 2001 port with all original campaigns, missions and modes, complete Russian localization, controller support, save/load, Freeboot/RGH/JTAG support, independently deliverable XEX and verified GOD packages, reproducible hashes and documentation, and acceptance on physical Xbox 360 hardware. The narrower one-mission v1.0 vertical slice is an engineering gate only; it must not silently replace the final product objective.

## Verified repository and CI observations

- Main was inspected at commit `3b55841807231756b48300f5f056792bac8e77a2`.
- PR #27 (`integration/v1-mission-xenia-fix`) is a draft integration branch. It combines a portable mission-lifecycle stub, renderer/Xenia fixes, and an original MAP preview path. The PR description explicitly says the result is a map-preview/render-pipeline milestone, not a playable mission.
- Fast Track run `47388606809` (#779) was in progress when checked. Smoke-first passed; host tests, static analysis and the source-level R101 gate passed; the XSDK/SDL-xenon build stage was still running. Private G3 and MAP/GM1 gates were skipped because the private source was not mounted into CI. Do not treat an in-progress workflow as a completed XEX build.
- A prior Fast Track run `47385909754` (#749) passed host tests, static analysis, R101, pinned XSDK, XEX2 build and retail import inspection. Its exact XEX pair was 532,480 bytes with SHA-256 `ec4fe0ca154a2969da7b2d6d97aed9d4e8b4f0484ce7394abb8f77bab4783c56`. This hash identifies that specific diagnostic build, not a playable release or a hardware-tested binary.
- An earlier original-`mission0.map` Xenia profile passed 41 one-second windows, minimum 59.936 FPS, maximum frame 17.587 ms, no >50 ms freezes and no reported physical-memory growth. This is emulator/host evidence only. It is not Xbox 360 frame pacing, thermal/soak, memory, or compatibility acceptance.
- `default.xex` is documented in the current README/CMake path as a byte-for-byte post-build copy of `StrongholdXbox360.xex` for dashboard discovery. It is a packaging alias, not a separate executable or separately compiled entry point.
- M-GOD is explicitly PENDING / NOT IMPLEMENTED. No real source-locked GOD sample and no physical dashboard/Aurora mount evidence have been accepted. XEX2 remains the only supported package until the GOD milestone closes.

## Runtime and gameplay code audit

### What is present

- `xbox360/main.c`: XEX startup, asset probes, Xenos SHBE image upload/draw, MAP preview path, camera/input handling, logging, frame sampling and texture-budget accounting.
- `xbox360/map_decode.c`, `map_tiles.c`, `map_preview_mesh.c`, `map_gpu.c`: MAP parsing/geometry and a preview mesh path. The original-map Xenia gate reported a valid 200x200 `mission0.map` with CRC `B7109A02`, 40,000 tiles, 160,000 vertices, 240,000 indices and four draws.
- `xbox360/shbe_decode.c` and baked atlas support: offline-baked SHBE images can be decoded and uploaded; GM1/TGX runtime decoding is intentionally not included in the production XEX path.
- `xbox360/gamepad_state.c` and `pad_commands.c`: stick shaping, dead zone, cursor/camera primitives and command/squad/radial-menu mapping primitives.
- `xbox360/economy_inventory.c`: a bounded, overflow-checked, atomic inventory ledger with quantities, reservations and capacity.
- `xbox360/build_order_queue.c`: a bounded build/order queue with cost reservation and cancellation/completion plumbing.
- `xbox360/graph_pathfinder.c`: deterministic Dijkstra over a caller-supplied CSR graph; the code itself explicitly leaves MAP adjacency/passability semantics to a verified adapter.
- `xbox360/unit_movement.c`: a movement-speed branch based on OpenSHC/Crusader-derived logic. Its header explicitly labels those semantics as fallback pending Stronghold 1 source verification.
- `game/mission_flow.c`: a small platform-independent lifecycle state machine (menu/running/paused/victory/defeat and elapsed tick count) with host tests.

### What is not yet present or integrated

- `main.c` does not call the mission-flow module or connect the inventory, build queue, pathfinder, unit selection/movement or pad command modules into a single game simulation.
- The inventory module intentionally contains no Stronghold-specific production rates, food consumption, taxes, resource names or prices. It is storage/transaction plumbing, not a functioning economy.
- The build queue does not yet create a placed building, reserve a real footprint, dispatch a worker, advance construction progress or connect to map collision.
- The pathfinder has no approved Stronghold 1 terrain/passability adapter. Its API is generic and cannot safely make gameplay decisions until MAP layer semantics are verified.
- The current mission-flow module tracks state transitions; it does not implement objectives, campaign scripting, economy, construction, workers, soldiers, combat, attack waves or victory/defeat rules.
- A full original campaign/game UI, selection-and-orders loop, combat damage/death, scripted mission waves, actual mission completion and Russian localization are not demonstrated by the current native runtime.
- Save/load, remaining campaign integration, final audio, GOD packaging and physical console acceptance remain open.

## Reference-source boundary

The pinned `sourcehold/Sourcehold` reference is MIT-licensed and targets Stronghold 1, so it is a useful research source for file formats and game logic. However, the inspected files are not a drop-in finished engine: `GameManager.cpp` depends on SDL and desktop facilities; `GameMap.cpp` currently generates random terrain tiles rather than reconstructing the serialized Stronghold map; and `Building.cpp` contains empty `Preview`/`Render` functions and coordinate conversion stubs returning zero. Treat it as a comparative reference and port verified algorithms behind the project's own native interfaces, not as a completed game to relink unchanged.

Crusader-derived OpenSHC rules are not proof of Stronghold 2001 behavior. Every gameplay rule adopted from that source requires an explicit Stronghold 1 validation source or a clearly marked provisional status.

## Outstanding asset/parser blockers

- The PR's real-data diagnostic reports `stronghold.mlb` parsing stops at entry 359, file offset `0x0000DC82`, reason `record_header_seek`; extracted text is partial (1,000 entries). The recent Xenia-only record-boundary telemetry is diagnostic, not a parser fix. Resolve this with a reproducible host fixture and regression test before depending on the full resource catalog.
- Private MAP/GM1 comparison gates are skipped in public CI because the private source mount/manifest variables are not available to the workflow. Keep proprietary source files out of public release artifacts and verify every bake input against a private SHA-256 manifest.
- Current public `ARHIVE/` contains 23 `Stronghold HD.partNN.rar` volumes, while `ARHIVE_LOCK.json` permits only `ARHIVE/README.md`. The public-source metadata-lock workflow failed at its proprietary-payload exclusion step. This is a repository-policy mismatch and a potential redistribution-rights risk. Do not delete, rename, move or overwrite these source volumes automatically; keep them unchanged until the owner deliberately decides on a private storage location and migration.
- The corrected private GM1 atlas result (512 groups, 258,240 pixels, zero pixel mismatches, 512x577 SHBE) is an offline pixel-validation result; it is not proof that the original map's terrain IDs select the correct tile/overlay groups in the runtime.
- GOD remains blocked on a real lawfully available reference container, provenance/hash, independent binary comparison, and physical mount/launch/extracted-XEX identity evidence.


### MLB boundary diagnosis added after the initial audit

The retained Xenia guest log from diagnostic run `47353831476` gives:
- Header metadata: `entries=1000`; file size: `56,454` bytes.
- Entry 350 starts at `0x0000DBE0`; the parser advances by 18 bytes per zero-length record.
- Entry 359 starts at `0x0000DC82`. Since `56,454 = 0x0000DC86`, only four bytes remain from that offset.
- The log does not record the four tail-byte values. Therefore the exact tail contents are not yet proven, but this is consistent with a file containing 359 complete records and a 4-byte trailer/padding region rather than 1,000 physical records.

The current PR #27 head `d0744e428d685a268a747681cfdaee8d88c5946b` includes `game/mlb_reader.c`. It treats the first WORD as upper-bound metadata, walks validated physical record boundaries, and permits up to 17 zero padding bytes. Its host fixture checks the same *shape class* (declared count 1,000, two physical records, four zero padding bytes) and malformed/truncated cases. This is a sounder contract than blindly looping 1,000 times, but it remains a **candidate fix** until a new Xenia run with the original binary reports `ASSET_MLB_SUMMARY` with a successful parse and the expected physical record count/padding. Workflow run `47389146931` was pending when checked; no result is claimed here.

## Hardware optimization audit

- The runtime has a fixed 96 MiB texture-budget constant and rounds Xenos allocations to 64 KiB pages. This is a texture-pool guard only. It is not a complete 512 MiB unified-memory budget and does not account for all CPU heaps, stacks, map/simulation state, GPU command buffers, display targets, system/runtime reservations or fragmentation.
- The current frame sampler records one-second FPS/frame-time summaries and counts frames above 50 ms. It does not yet provide a full CPU/GPU split, per-thread utilization, P50/P95/P99 frame-time distribution, I/O stall attribution, memory high-water marks across all allocators, or a long-duration physical-console soak report.
- The 720p internal render target with dashboard/hardware output scaling is the current design. Do not describe it as native 1080p rendering.
- Xenia FPS values are development diagnostics and must not be promoted as Xbox 360 hardware performance.
- Do not assign worker threads or VMX128 optimizations by assumption. Measure the hot paths (map batching, pathfinding, unit updates, economy tick, resource decode/I/O) first, then apply parallelism/vectorization where profiling shows a gain and where game-state determinism is preserved.

## Required next engineering sequence

1. **Close the original data foundation:** fix the MLB entry-boundary/parser defect with tests; validate required indexes/resources against the original installer; mount the private, hash-locked MAP/GM1 source for CI without publishing proprietary payloads.
2. **Create the portable simulation core:** deterministic fixed-step host/Xbox shared code for Stronghold 1 resource production/consumption, building placement/footprints/construction progress, worker dispatch, unit state/orders, combat and mission scripting. Every rules table must cite an original Stronghold 1 source or remain explicitly provisional.
3. **Finish a PC-hosted playable vertical slice:** the same `game/` source must run with keyboard/mouse and complete the selected mission to victory or defeat. Host tests must cover economy transactions, placement, job queues, worker assignment, navigation, combat and mission outcomes.
4. **Integrate that same simulation into the native Xbox runtime:** connect controller commands to selection/orders/building, connect simulation state to the Xenos renderer and HUD, then prove the same mission loop on Xenia as a diagnostic.
5. **Profile and optimize for Xenon/Xenos:** implement complete allocator accounting, frame-time percentiles, CPU hot-path timing, texture/I/O high-water marks and stress scenarios. Choose performance targets only after physical-console measurements; record build SHA, dashboard/kernel, storage source, map, population/unit count, frame pacing and memory peaks.
6. **Physical Freeboot acceptance:** cold boot, repeated launch, full mission completion, controller, display, stability soak and logs on actual hardware. Xenia and CI do not close this gate.
7. **Complete the owner's final scope:** all original campaigns/missions/modes, full Russian localization, save/load, separate XEX and verified GOD packaging, reproducible SHA-256 manifest and technical documentation. The one-mission vertical slice is only the first acceptance milestone.

## Acceptance language

Use only these states in the journal:
- **PASS** — a test completed with retained evidence for the stated scope.
- **DIAGNOSTIC PASS** — a parser/renderer/emulator/host test passed but does not prove full gameplay or hardware.
- **SKIPPED** — deliberately not run or unavailable; never report as pass.
- **BLOCKED** — a named dependency prevents progress.
- **NOT IMPLEMENTED** — no code/functionality exists for the requirement.
- **PHYSICAL CONSOLE PASS** — only when the corresponding action was actually observed on a real Xbox 360 and evidence is retained.

A successful compile, XEX container, static test or Xenia session must never be described as a complete game.


## Owner-confirmed product and performance acceptance requirements

The following is the authoritative final scope. The one-mission vertical slice is an intermediate engineering gate and cannot replace any item below.

### Required final deliverables

1. A project-owned native `default.xex` containing the actual ported game executable for Xenon/PowerPC. A post-build byte copy/rename of another XEX is not a separate executable and is not sufficient evidence by itself.
2. The complete original Stronghold 2001 game loop and content.
3. Every original campaign.
4. Every original mission and game mode.
5. Complete Russian localization of all player-facing text and relevant UI/help content.
6. Full Xbox 360 gamepad control, including selection, camera, building, orders, menus and text entry where required.
7. Robust save/load with versioning, validation and recovery tests.
8. Stable launch and play on physical Xbox 360 Freeboot/RGH.
9. A complete, mountable GOD package.
10. A separate JTAG/RGH XEX folder package.
11. SHA-256 manifests, reproducible build instructions, asset provenance, known limitations and test reports.

### Performance acceptance targets

| Metric | Target | Required evidence |
|---|---|---|
| Internal render resolution | 1280x720 | Runtime configuration/log plus framebuffer verification |
| Frame rate | Target 60 FPS | Physical-console frame-time capture, not CI/Xenia FPS |
| Frame pacing | 16.67 ms budget per frame | Average and P50/P95/P99/max frame time by test scenario |
| Stability | No critical drops, hangs or crashes | Repeatable 30-minute minimum soak per representative stress scenario, then extended soak before release |
| Large battles | No gameplay degradation | Maximum-population/multi-unit stress maps; orders, combat and AI remain responsive |
| Memory | No leaks, overruns or uncontrolled fragmentation | High-water marks for every allocator/pool, allocation-failure tests, repeated map/load cycles |
| Loading/transitions | No hangs | Repeated cold launch, campaign/map transitions and asset streaming with timeout logs |
| Save/load | 100% recovery of valid test saves | Round-trip tests, interrupted-write/corrupt-save tests and campaign-state comparisons |
| Compatibility | Physical Xbox 360 Freeboot/RGH | Console model, dashboard/kernel, launch method, storage path, build SHA-256 and retained test log |

The 60 FPS and 16.67 ms values are targets, not claimed achievements. If any worst-case original-game scenario cannot sustain the target on actual hardware, profile the bottleneck and document the measured result before selecting a controlled fallback; do not hide it behind average FPS.

### Hardware-aware implementation rules

- Target Xbox 360 Xenon (three cores / six hardware threads), Xenos GPU, 512 MiB unified system memory and 10 MiB eDRAM. Respect the actual runtime/system reservations; do not assume all 512 MiB is available to the title.
- Keep CPU simulation deterministic. Profile the main thread and worker threads before parallelizing economy, pathfinding, unit AI or rendering preparation.
- Treat VMX128 as an optimization option only after a correct scalar implementation and measurable hot path exist.
- Budget all allocations, not only textures: executable/runtime, CPU heaps, map data, unit state, pathfinding, audio, GPU resources, render targets, command buffers, stacks and fragmentation.
- Use eDRAM for appropriate render/depth/MSAA targets according to the Xenos render path; do not treat it as general-purpose texture memory.
- Keep the 720p internal render target as the baseline. Higher output modes may use console scaling; do not call that native 1080p rendering.
- HD assets must be selected by per-resource comparison and profiled memory/streaming cost. Do not wholesale replace original game data with an unrelated edition's files.
- Optimize actual Stronghold workloads: dense settlements, large armies, simultaneous combat, siege equipment, fire/smoke, map transitions, long simulation sessions and save/load.

## Newly audited Library source archives (2026-12-04)

The three visible Library archives were materialized read-only and their container SHA-256 values calculated. RAR directory metadata was parsed without extracting or modifying source files.

| Archive | Bytes | SHA-256 | RAR file entries | Total uncompressed bytes |
|---|---:|---|---:|---:|
| `Stronghold 2001.rar` | 91,185,404 | `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95` | 859 | 171,999,740 |
| `Stronghold DE.rar` | 166,014,178 | `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3` | 794 | 223,897,650 |
| `Stronghold HD.rar` | 102,000,652 | `0307d70549c3dd84aa90d0dc28cf0d7536d77daa69d65dda016b1313845aa54e` | 837 | 196,148,918 |

These values identify the three Library container files in this audit; they are not yet a complete per-member CRC/SHA extraction audit. Archive CRC validation and extraction-to-staging remain separate tasks.

### Archive comparison results

- Original vs HD: 694 relative-path matches; 687 match both uncompressed size and RAR CRC; 7 same-path files differ; 165 original-only files; 143 HD-only files.
- The seven changed same-path entries are `sh.tex`, `stronghold.cfg`, `Stronghold.exe`, `gfx/startup screen.tgx`, `gfx/edge_military_1280r.tgx`, `gm/interface_buttons.gm1` and `stronghold.mlb`.
- The original `Stronghold.exe` is 2,352,416 bytes; the HD archive's `Stronghold.exe` is 2,787,616 bytes. Neither executable is an Xbox 360 binary. Do not substitute the HD PC executable into the native XEX. The original PC executable remains the primary behavioral/reference target until source-level semantics and binary provenance are established.
- The original and HD archives share most common asset paths, but the HD archive also contains additional resolution-specific graphics. This is the strongest candidate set for controlled HD asset upgrades; every replacement still needs format, palette/alpha, dimensions, runtime memory and visual checks.
- The DE archive has no relative-path overlap with either original or HD archive in this inventory. Its structure is a separate `Images/` and `Streaming Assets/` content layout. Treat it as a visual/reference source only after individual asset provenance, licensing and technical compatibility checks; it is not a drop-in Stronghold 2001 resource archive.

### Source handling

All three source archives remain unchanged in Library. Do not upload their proprietary payloads to the public GitHub repository. For production asset baking, use a private immutable source location with a manifest of per-file SHA-256 values and pinned source revision. Public CI should receive only non-proprietary fixtures or securely mounted private inputs, and must report unavailable private gates as SKIPPED/BLOCKED rather than PASS.
