# Xbox 360 PC-to-Xenon porting prior-art review

**Review date:** 2026-12-08  
**Target project:** Stronghold HD 1.11 PC → Xbox 360 Xenon / FreeBoot-RGH-JTAG  
**Scope:** Public repositories supplied by the project owner, related Xbox 360 porting repositories, available engineering notes, and public community reports. This is a bounded technical review, not a claim that every GitHub repository, forum or private chat has been exhausted.

## Executive decision

**Keep the current PCRecomp + bounded x86 guest runtime + XSDK/XEX2 architecture. Do not restart the project around XNA, libxenon, Unity/WASM, or an Xbox 360 game recompiler.**

Stronghold HD is a native **x86-32 PE32** program with no base-relocation directory and `IMAGE_FILE_RELOCS_STRIPPED`. The console target is **PowerPC Xenon**. The project already has a source-hash-pinned PCRecomp pipeline, an explicit x86 CPU state, bounded guest memory, a Xenon dispatch table, an XSDK build and a project-specific resource renderer. The most useful lessons from other ports are therefore:
1. complete and prove the indirect-control-flow closure;
2. make guest semantics exact before dispatch registration;
3. run the same deterministic workloads on a host reference harness and the console;
4. profile the real Xenon bottlenecks before optimizing;
5. treat graphics, audio, input, saves, file I/O and release acceptance as separate, testable subsystems.

The supplied projects demonstrate several distinct porting methods. They are **not interchangeable**:
- source-port / engine rewrite;
- static recompilation of native code;
- managed-code / WASM translation plus a replacement engine;
- hand-reimplementation of game logic;
- original-Xbox/other-console recompilation, which is not the reverse direction needed here.

## 1. Prior-art matrix

| Project / example | Actual approach observed | What transfers to Stronghold | What does not transfer |
|---|---|---|---|
| [isaac360](https://github.com/dougieprishpreed/isaac360) | Native PC x86 game and dependency functions are analysed and translated ahead of time into C, then compiled for Xenon. Explicit guest CPU state, guest-memory helpers, function tracing, register-flow analysis, host replacements for profiled hot paths. | Best direct reference for the current PE32 recompilation approach: per-function CPU state, dataflow, traces, host-vs-console differential checks and profile-driven native hot paths. | Its EXE and dependencies have relocation information and exact version locks. Stronghold's selected PE has no relocation directory; do not copy relocation-driven discovery assumptions or its generated function addresses. |
| [crab360](https://github.com/dougieprishpreed/crab360) | Game logic is hand-ported class by class from IL2CPP-derived information into C++; a replacement engine implements lifecycle, data, rendering, physics, UI, audio and platform services. | Completeness auditing: reachable methods, behaviour differences, serialized fields, events, callbacks, data classes and explicit waivers. Also strong Xenon profiling and I/O/memory/audio practices (see §4). | This is not a general x86 EXE translator. Rewriting all Stronghold logic would discard the substantial PE32 recovery already done. |
| [spire360](https://github.com/dougieprishpreed/spire360) | Managed game logic is compiled NativeAOT → WASM and translated with w2c2; a new presentation engine loads converted game assets. xSDK is the console backend. | Host tools, fixed-delta simulation, scripted controller events, deterministic session replay, frame/resource/audio logs and content-coverage runners. | WASM/NativeAOT is a managed/.NET pipeline. Stronghold's native PE32 code cannot be fed into it as a substitute for x86 lifting. |
| [balatro360](https://github.com/dougieprishpreed/balatro360) | A small LÖVE-compatible C/C++ runtime runs the original Lua game code with a new graphics/audio/platform layer. Host Linux build plus PPC checks. | Minimal subsystem surface; reproducible input traces; deterministic RNG/FP tests; separate performance profiling for logic, rendering and audio; big-endian test builds. | Its Lua API boundary does not replace Stronghold's Win32/DirectDraw/Miles/Bink ABI. |
| [clover360](https://github.com/dougieprishpreed/clover360) | Unity/C# code is patched via Mono.Cecil, compiled through NativeAOT/LLVM → WASM → w2c2 → C; a custom Unity-like engine runs the port. | Useful architecture for managed Unity games: preserve original gameplay logic behind a deliberately small engine API, and convert assets offline. | Not applicable to Stronghold's native x86 PE32 executable; Mono.Cecil cannot transform its machine code. |
| [skate3recomp-plus](https://github.com/dougieprishpreed/skate3recomp-plus) | A community enhancement fork of Skate 3 recompilation, targeting PC; not an Xbox 360 game build. | Treat it as a quality/maintenance case study (diagnostics, renderer, controller, audio, load and leak fixes), not as a Xenon toolchain. |
| [homebrew-app-catalogue](https://github.com/dougieprishpreed/homebrew-app-catalogue) | Catalogue metadata and release/package conventions for Xbox 360 homebrew. | Keep XEX and user-owned game data separate; hash every release file; respect FATX path and package constraints. | Does not implement gameplay, a graphics backend or a PE32 runtime. |
| [xenosworks/xsdk](https://github.com/xenosworks/xsdk) + [vulkan4xenon](https://github.com/xenosworks/vulkan4xenon) | Native retail-kernel XEX toolchain and direct Xenos/Vulkan-style GPU layer, developed with real RGH hardware evidence. | Current project toolchain direction; consult its current parity, hardware, pitfalls and sample docs for each API used. | Does not provide a Win32 compatibility layer for Stronghold or translate PE32 game logic. |
| [frankischilling/libSDLx360](https://github.com/frankischilling/libSDLx360) | Historical SDL 1.2-style Xbox 360 layer over D3D9, XAudio2, XInput, Xbox files and threads (XDK-era). | Historical platform adaptation reference for input/audio/filesystem/threading. | Legacy XDK project; not a drop-in for the current XSDK codebase and not a Stronghold engine. |

### How to interpret the direction of recompilation

A number of current online “Xbox 360 recompiled games” indexes describe **Xbox 360 PowerPC → PC**, commonly through XenonRecomp/ReXGlue. That is the reverse direction from this project. Those repositories can teach control-flow recovery, conservative jump-table bounds, testing and runtime decomposition, but their generated code and target runtime cannot be copied into a PC → Xenon port. The distinction between recompilation, a source port, a hybrid port and a reimplementation must be maintained; the community index at [pcport.games](https://pcport.games/platforms/xbox-360/) documents these categories.

## 2. Relevant PC-to-Xbox 360 examples supplied by the owner

### GTA III / Vice City — 18woldemar

Public community reporting attributes the Xbox 360 ports to 18woldemar and says they use the reconstructed PC source projects **re3/reVC**, a Direct3D 9 renderer, XAudio2, and a console-specific platform layer. The same report describes full mission progression at 1280×720 and optional MSAA up to 4×. This is the closest supplied example of a PC game whose reconstructed source is adapted into a native Xbox 360 XEX.

**Transfer:** prefer a narrow platform ABI; port the game logic while adapting graphics, audio, input, storage and timing to Xenon; measure each service on actual console hardware.  
**Limit:** this is source-based reconstructed game code, not proof that arbitrary x86 PE32 binaries can be run on Xenon. Its code/engine is not the Stronghold PE32 runtime.

### Fallout 2 — Karoless 2026

The public community listing states that the JTAG build is based on **Fallout 2 Community Edition** source, with Russian text and voice, and uses the player's Fallout data (including `master.dat` and `critter.dat`). Fallout 2 CE itself is a C++ playable reconstruction built on Fallout 2 Reference Edition, which recovered the original engine's source-level behaviour.

**Transfer:** when a maintained source-level reconstruction exists, it can be much cheaper and safer than translating an opaque legacy executable. Preserve game-data ownership and keep data archives separate from the platform runtime.  
**Limit:** this does not demonstrate a general PE32-to-Xenon translator; the source-level code and build adaptation are the decisive prerequisite.

### Heroes of Might and Magic III: Horn of the Abyss — Amator 1989 V2.2

The public Xbox Fan listing confirms a JTAG build credited to Amator 1989, with Russian interface and audio. I did **not** locate a public source repository, reproducible build recipe or verified source-engine attribution for this exact Xbox build. VCMI is an open-source rewrite of the Heroes III engine, but that alone does not establish that this particular Amator build uses VCMI or that it supports the same HotA build.

**Transfer:** record this as proof that a strategy game with extensive data-driven content can be packaged and operated as a JTAG title, but do not infer its implementation details. Until an authoritative source or developer note is found, the engine and porting method remain **unknown**.

## 3. Existing Stronghold technical position (source-locked)

The current source identity is the Stronghold HD 1.11 PE32 executable:
- Size: **2,787,616 bytes**
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`
- Image base: `0x00400000`
- Entry: `0x005394D4`
- Architecture: PE32 / i386
- Base-relocation directory: absent; `IMAGE_FILE_RELOCS_STRIPPED` is set.

The project has:
- a PCRecomp revision pinned at `904ac3129d0c9d05efbeec19a1dce6abbe7f5d26`;
- a structural function catalogue with **7,434 rows** (4,168 starts, 3,266 aliases), **2,059,552 recovered instructions**, and 96.41% reported .text coverage;
- a direct-call closure of **1,586 functions** in the latest gate ledger;
- a Xenon guest CPU/dispatch and bounded guest memory layer;
- an XSDK XEX2 build;
- separate MAP/GM1/terrain resource modules and the G2 paired-map protocol.

The catalogue/closure are static recovery measurements, not semantic or runtime proof. The current gate ledger still reports:
- **G1 partial:** 647 indirect CALL sites; 10 indexed-jump bases and a 3.59% .text recovery gap remain. The register-indirect analysis reports 509 sites: 207 exact IAT identities, 238 non-IAT candidates, 5 path conflicts and 59 partial/unknown (the exact counts are revision-bound).
- **G2 pending:** source MAP parser/corpus scans pass, but genuine paired edits from the original Stronghold 1 editor, screenshots, three comparator CSVs, held-out evidence and per-map verdicts are absent.
- **G3 partial:** direct-call translated C compiles/links for Xenon; this is not differential or gameplay acceptance.
- **G4 partial:** original PE entry integration is wired in the experimental build path, but PE entry → CRT → WinMain is not runtime-proven.
- **G5 partial:** Xenia process survival for roughly 15 seconds only; not original-game startup, visible frame, playability or an eight-hour soak.
- **G5b pending; G6–G10 pending.**

Do not convert any of these states to PASS based on a successful compile, static scan, Xenia process survival, or a documentation-only change.

## 4. Transferable engineering practices worth adopting now

These are lessons reported by the maintainers of the supplied Xbox 360 ports. Hardware numbers are specific to their measured setup; remeasure them in Stronghold rather than treating them as universal constants.

### 4.1 Deterministic host reference before hardware

Adopt the Spire360/Balatro360 pattern:
- fixed simulation delta and deterministic clock/random seed in host tests;
- scripted controller events by simulation frame;
- capture checkpoints (screen hashes/images, key state, world/simulation state);
- record a compact trace for every reproduced bug;
- replay the same trace against the Windows reference, translated host runtime and Xenon build;
- keep render frame pacing separate from simulation tick count.

This gives a reproducible PC reference and turns menu/mission tests into regression tests. Add a scripted minimum path: boot → main menu → new campaign → mission load → in-game camera movement → pause/menu → save → reload → quit. The test should fail on the first missing marker rather than relying on “the process stayed alive.”

### 4.2 Profile Xenon as a different machine

Crab360 reports that Xbox 360 file-open latency, small-buffer stdio, GPU staging readback, allocator fragmentation, audio decode and first-play sound loads were material bottlenecks in its own port. Its engineering notes include:
- open pack files once; avoid repeated path traversal;
- test larger read buffers and asynchronous/chunked loading instead of small repeated `fread` calls;
- keep read sizes bounded so loading does not starve audio;
- profile GPU allocations and suballocate rather than issuing many tiny allocations;
- give streamed audio an independent feeder/decode path;
- poll controller state faster than the render rate if brief button taps are lost at low FPS;
- keep the console presenting frames during loading so Guide/XAM overlays can still appear;
- write stage/frame heartbeat logs because a console fault may halt logging without a useful host exception.

**Stronghold adaptation:** instrument the current asset loader and DirectDraw surface path with timings and counts first. Then optimise only demonstrated hot paths. Keep large files and offsets compatible with the target C library's actual file-offset width; do not assume 64-bit `off_t` unless the active XSDK build proves it.

### 4.3 Use an explicit compatibility contract

The PCRecomp and crab360 approaches agree on this: an API name being present is not evidence that the game gets correct behaviour.

For each required Win32, DirectDraw, multimedia, timing, file, input and sound call, retain:
- exact imported name/ordinal and calling convention;
- argument/return ABI;
- memory ownership and side effects;
- callback/re-entrancy behavior;
- thread and synchronization behavior;
- error/failure semantics;
- unit tests and at least one runtime trace for the actual game path.

For Stronghold the two outstanding Kernel32 imports are `RtlUnwind` and `RaiseException`. They must receive verified SEH/unwind semantics; a no-op mapping would turn real control-flow into silent corruption.

### 4.4 Indirect control flow must be proven, not guessed

ISAAC360's analysis demonstrates how relocation roots and register-flow analysis can expand an x86 function graph. Stronghold cannot simply copy that root-discovery mechanism because the selected executable has no relocation directory.

Use the current Stronghold path:
1. exact PE hash + bounded PCRecomp CFG;
2. same-block and cross-block reaching definitions;
3. separate indexed-call-table scan with source bytes and catalog classifications;
4. classify each target as a real function start, alias, IAT import, interior-code candidate or out-of-image value;
5. retain all path conflicts and unknown paths;
6. register a target only after byte-boundary, calling-convention and differential evidence.

The conservative principle in [xenon-jumptables](https://github.com/xdzleo/xenon-jumptables) is useful even though it analyses the opposite instruction set: only publish a table when the base, bound and every target are proven; skip ambiguous tables instead of manufacturing a target list. Its PPC-specific instruction recognizers are **not** reusable for Stronghold x86.

### 4.5 Audit port completeness beyond function names

Use crab360's audit concept for Stronghold's subsystems:
- every reachable game method/call path is either implemented or explicitly unresolved;
- every loaded resource/data record has a consumer or a reviewed reason for omission;
- every visible UI state has input and rendering coverage;
- each audio event has an actual audio path;
- every save field written by PC is restored by Xenon and vice versa;
- every compatibility exception is tied to a test and an owner-approved waiver.

A menu boot is not a system-completeness metric. The final acceptance manifest already requires terrain, MAP, GM1, graphics, buildings, units, menus, input, save/load, audio and video all to be independently PASS.

## 5. Recommended Stronghold work order

| Priority | Task | Exit evidence | Gate |
|---:|---|---|---|
| P0 | Resolve indirect CALL/jump targets, including the 647-site ledger and 10 indexed-jump bases. | Every site classified with proof, explicit unresolved list, no guessed dispatch registrations; tests and hash-bound CI artifact. | G1 |
| P0 | Close Win32 ABI/SEH: `RtlUnwind`, `RaiseException`, thread/TLS and exception propagation. | Function-level differential tests plus trace from original PE entry/CRT/WinMain. | G1/G4 |
| P0 | Lift and differential-test an actual startup vertical slice; compile and execute the *same* slice on host and Xenon. | PE entry → CRT → WinMain → first game-loop iteration; deterministic trace agrees with PC reference. | G3/G4 |
| P1 | Make original Stronghold 1 MAP-pair evidence. | At least three isolated editor edits; two visual outcomes; one held-out pair; screenshots, MAP hashes and all three comparator CSVs. | G2 |
| P1 | Connect the guest's DirectDraw surfaces to the Xenos presentation path. | Repeatable visible real game frame, screenshot comparison and frame-stage trace. | G5 |
| P1 | Implement real input/audio/storage and resource loading. | Scripted controller path, audio callback/stream test, save/load round trip, data inventory. | G6–G8 |
| P1 | Campaign/system vertical slices. | Mission start, units/buildings/economy/AI/pathfinding/combat/menu paths and deterministic replay against PC. | G7–G9 |
| P2 | Physical hardware, soak, package and release. | RGH/JTAG/Aurora tests, 1080p and ≥8 h soak with hashed logs/screenshots; exactly one primary XEX and verified package; separate GOD gate. | G10–G12 |

### G2 is not a GitHub-research problem

The project already has extensive source MAP corpus scans. None of those scans supplies the missing causal ground truth: “I performed exactly this operation in the original Stronghold 1 editor, and the screen shows exactly this terrain outcome.” A PC/DE/Crusader map, a random map pair, a synthetic MAP mutation, or a correlation between section values is not an acceptable replacement. Keep G2 pending until the genuine source-editor experiment bundle exists.

### G4–G10 are not one monolithic blocker

Do not attempt a giant “finish everything” patch. Each gate should have its own small vertical slice and immutable evidence:
- execution path before broad campaign logic;
- visible frame before visual polish;
- input/save/audio/video individually;
- then campaign completeness and physical-console soak.

## 6. Source links and evidence boundaries

### Supplied repositories inspected
- https://github.com/dougieprishpreed/clover360
- https://github.com/dougieprishpreed/isaac360
- https://github.com/dougieprishpreed/crab360
- https://github.com/dougieprishpreed/spire360
- https://github.com/dougieprishpreed/skate3recomp-plus
- https://github.com/dougieprishpreed/homebrew-app-catalogue
- https://github.com/dougieprishpreed/balatro360
- https://github.com/dougieprishpreed/cuphead360
- https://github.com/xenosworks/xsdk
- https://github.com/xenosworks/vulkan4xenon
- https://github.com/frankischilling/libSDLx360
- https://github.com/xdzleo/xenon-jumptables

### Community reports inspected
- GTA III / Vice City by 18woldemar: https://www.tokyogamesrgh.com.br/post/grand-theft-auto-iii-xbox-360-rgh-pt-br-port-recomp-2026-gta-3-gta-iii
- Fallout 2 JTAG / Karoless 2026 listing: https://telemetr.io/en/channels/1298102584-xbox_fan_forum
- Xbox Fan release index (includes HoMM3 HotA / Amator 1989 V2.2): https://xboxfan.ru/pages/novie_relizi
- VCMI upstream engine information: https://vcmi.eu/

Community file listings establish that a package was advertised and provide credits/metadata; they do not prove source lineage, exact build recipe, full campaign completion, stability or hardware performance unless the report explicitly provides that evidence. For the HoMM3 HotA port, the public source method remains unverified.

### Current project documents that remain authoritative
- `gates.status` — live gate ledger and evidence references.
- `G2_PAIRED_MAP_EXPERIMENT.md` — original-editor MAP-pair protocol.
- `tools/release/MILESTONE_RUNNER.md` — fail-closed final release acceptance contract.
- `docs/PCRECOMP_HD111_INTEGRATION_AUDIT.md` — exact PE identity and PCRecomp integration boundary.
- `docs/R2_8_PCRECOMP_XENON_ABI_COMPATIBILITY_2026-12-05.md` — CPU/guest-memory/SEH ABI gap.
- `docs/R2_PCRECOMP_XENON_RUNTIME_AUDIT_2026-12-05.md` — target runtime requirements.
- `docs/STRONGHOLD_HD_PCRECOMP_CATALOG_QUALITY_AUDIT_2026-12-06.md` — catalogue bounds and coverage limits.

**Bottom line:** use other projects' measured techniques and acceptance discipline, not their unrelated code paths. The current Stronghold architecture is viable as the chosen route, but the port is not yet a playable release. The fastest honest route is to close control-flow + SEH, prove the first original game-loop trace, then bring up a real frame and the independent gameplay services in tested slices.
