# Xbox 360 Porting Technology Survey and Engineering Plan

**Journal date:** 2026-12-09  
**Project:** Stronghold HD (Windows x86 PE32) → native Xbox 360 XEX2  
**Target:** Freeboot / RGH / JTAG, Aurora  
**Status:** Research programme and engineering plan; not a claim that every listed project has been fully audited or that the port is playable.

## 1. Non-negotiable release requirements

- Deliver the complete Stronghold HD game, not a 1 MB stub, launcher, diagnostic renderer, or sample.
- Preserve the original content corpus (owner estimates approximately 800 MB with all materials). Final installed size may vary with conversion, compression, alignment, and packaging; no content is to be removed merely to shrink the build.
- Retain all required campaigns, maps, game data, textures, models, interface, fonts, music, sound effects, speech and other original materials, subject to provenance and compatibility checks.
- Native Xbox 360 XEX2 executable for Xenon; complete game runtime and controller support.
- Russian localization integrated and verified in-game.
- Installable folder/package for Freeboot/RGH/JTAG and Aurora.
- Acceptance requires real gameplay, save/load, sustained stability, visual/audio evidence, performance measurements, and physical-console validation. Xenia is useful for iteration but does not replace hardware acceptance.

## 2. Source and current engineering baseline

- Repository: `l3xtownbeats/STRONGHOLD-XBOX360`, branch `main`.
- Latest known main commit at journal creation: `ddd2874db002dc7747fea77a9de71ad1002212d2`.
- Original Windows executable: `Stronghold.exe`, 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Standard XEX2: 851,968 bytes, SHA-256 `7931fceb342cee7d792e1c3e6b0600759d8181d9bba2fcccd70029784145992c`. This is a diagnostic asset-probe / SHBE-MAP renderer, not a complete port.
- PCRecomp direct-call closure: 1,559 reachable function entries; 5,170 direct-call references; 1,446 unique direct targets; 627 indirect-call sites. All 1,559 lifted functions passed the zero-TODO translation gate and Xenon PPC compilation / isolated XEX2 link passed. This is coverage and compile/link evidence, not proof of correct execution.
- Runtime blocker observed under Xenia: access violation at guest EIP `0x0053F3E0`, exception `0xC0000005`, reached after dispatch `0x0053818B`. This address is a locally registered CRT SEH handler. The probe was extended to disassemble this exact address and a regression test was added; the disassembly result must be inspected before changing runtime behavior.
- Latest exact source updates before this journal: commit `1195b717e702e13f422b2edd3c0bcef590630df5` added the handler target; commit `ddd2874db002dc7747fea77a9de71ad1002212d2` added its test.
- The full port is not yet achieved. No verified downloadable complete XEX/JTAG package exists.

## 3. Port survey — candidate projects and what to extract

The Reddit collection is a discovery index, not a certification list. Some entries may be prototypes, wrappers, emulators, private projects, renamed projects, or unavailable repositories. Each candidate must be checked against its actual source, build scripts, license, release artifacts and real-console evidence before treating a technique as proven.

### Highest-priority comparative targets

| Candidate | Engineering questions |
|---|---|
| GTA III / Vice City ports | How original PC engine code is adapted; filesystem, input, audio, renderer and memory boundaries; how much source code is available. |
| Half-Life 1 / Quake 3 Arena | Reuse of portable engine code; platform abstraction; renderer and audio backends; threading and input. |
| Sonic Mania / RSDKv5 | Resource loading, platform layer, controller mapping, timing and 2D rendering on Xbox 360. |
| Among Us / Balatro360 | How a non-native PC game is packaged, how runtime dependencies are handled, and whether the method is a true native port, compatibility layer, or engine recreation. |
| FNAF Recomp | Recompilation workflow, guest ABI, function recovery, generated code, runtime support and test strategy. |
| Shipyard-based N64 projects (e.g. Ocarina of Time / Majora's Mask projects) | Recompiler architecture, platform services, graphics command translation and asset pipelines; do not assume N64 graphics paths transfer to DirectDraw. |
| SwanStation / other emulation-oriented projects | Dynamic recompilation, CPU/GPU synchronization, timing, memory translation and profiling; treat as emulator techniques, not a drop-in port. |
| Fallout 1 and other classic PC ports | Legacy PC API replacement, data-file compatibility, input/UI and save-game handling. |
| Unreal Tournament 99 / Xefu-related work | Compatibility-layer boundaries, executable loading and API coverage; validate exact target and runtime behavior. |
| Native homebrew (Minesweeper, Flappy Bird, Xbox Invaders, Super Mario War, etc.) | Minimal XEX startup, XAM/XInput, rendering, audio, packaging and controller examples. These do not solve the original PC engine problem. |

### Required per-project audit record

For every entry in the Reddit list and relevant comments, record:
1. Canonical repository / release URL and exact commit or release tag.
2. Project type: source port, recompilation, emulator, compatibility layer, wrapper, engine recreation, or homebrew.
3. Original target architecture and target Xbox 360 execution architecture.
4. License and whether redistribution of code/assets is permitted.
5. Build system, compiler, SDK/toolchain, reproducible build instructions.
6. Executable format and loader assumptions (XEX2, XBE, ELF, interpreter, runtime).
7. CPU strategy: source recompilation, static recompilation, dynamic recompilation, interpretation, or emulation.
8. Graphics API and translation path; shader compiler and GPU synchronization.
9. Audio API, mixer, streaming and latency handling.
10. Controller, keyboard/mouse mapping and event model.
11. Filesystem, archive/resource loader, memory budget and streaming.
12. Threading, synchronization, timers and exception behavior.
13. Tests, benchmarks, frame-time data, known bugs and compatibility matrix.
14. Evidence of execution on physical Xbox 360, distinguishing video evidence from source-only or emulator-only evidence.
15. Reusable implementation patterns and explicit non-applicable techniques for Stronghold.

Do not label the survey “complete” until each discoverable entry has a filled audit record and unavailable/private entries are explicitly marked.

## 4. Modern methods and tools to prioritize

### A. Execution and CPU
- Continue PCRecomp as an evidence-driven route because the exact original x86 PE32 is available and direct-call lifting already exists.
- Close indirect control flow using static analysis plus runtime traces: IAT resolution, function pointers, vtables, callbacks, jump tables, exception paths and dynamically discovered targets.
- Use differential tests: execute selected original x86 routines in a controlled reference environment and compare outputs, memory effects, flags/registers where relevant, and serialized state against the Xenon translation.
- Preserve guest x86 semantics explicitly: calling conventions, stack layout, x87/SSE behavior where used, integer overflow, alignment, TLS, SEH, atomics and thread-local state.
- Maintain a fail-closed unresolved-target policy. Never replace unknown guest behavior with silent success or arbitrary stubs.
- Add a symbol/function database with provenance, address ranges, call edges, confidence, test coverage and generated-code hashes.

### B. Win32 / runtime compatibility
- Build an API inventory from the PE imports and runtime traces; bind only APIs with verified signatures and behavior.
- Implement a small, testable compatibility layer for the exact APIs the game uses rather than attempting an unbounded full Win32 clone.
- Treat SEH as a first-class subsystem: registration chain, exception record/context layout, handler search order, dispositions, nested exceptions, unwind, nonvolatile register restoration, TLS and thread semantics.
- Add per-API ABI tests and guest-side smoke tests. Instrument every HLE call with arguments, return values, last-error changes and memory ranges.

### C. Graphics
- Establish the actual rendering contract used by Stronghold: DirectDraw surfaces, pixel formats, palettes, blits, locks, clipping, presentation cadence and window/message interactions.
- Compare three paths before committing: (1) implement the narrow DirectDraw subset used by the game on Xenos; (2) translate an intermediate software framebuffer to Xenos; (3) replace only the renderer while preserving game logic.
- Use Xenos-native GPU resources and shaders through the pinned XSDK toolchain; do not assume Vulkan or desktop D3D libraries are available on Xbox 360.
- Add image-differential captures against the original PC game at fixed scenes and resolutions. Track pixel error, palette correctness, alpha, scaling, frame pacing and UI alignment.
- Keep the 720p internal render profile as a measured baseline; do not claim native 1080p rendering without hardware evidence.

### D. Audio
- Inventory DirectSound / WinMM / other actual imports and runtime calls.
- Implement the minimum verified audio subset with correct sample formats, channel count, mixing, streaming, pause/resume, volume and device lifecycle.
- Compare captured PCM output and latency against the reference where possible. Test long-running music and effects under gameplay load.

### E. Assets and storage
- Preserve the complete original corpus (approximately 800 MB per owner estimate); record per-file hashes, source archive provenance, format, dimensions, dependencies and conversion status.
- Keep proprietary source assets out of the public Git repository. Use a private, commit-pinned asset store and manifest for CI/release assembly.
- Convert only when required by Xbox 360 runtime or performance; retain original masters and reversible conversion tools.
- Add archive parsers with bounds checks, fuzz tests, corruption tests and deterministic outputs.
- Stream large assets where practical; measure HDD throughput, decompression cost, memory pressure and fragmentation. Never assume all source assets must be loaded into RAM simultaneously.

### F. Input, UI and platform services
- Map Xbox 360 controller state to the original game's command model; test dead zones, repeat, focus, menus, pause, edge-triggering and simultaneous input.
- Replace desktop window/message assumptions with a deterministic game event loop and controller-first UI.
- Validate file paths, save-game locations, profile behavior, timers, suspend/resume and Aurora launch behavior.

### G. Performance and reliability
- Profile on actual Xenon/Xenos hardware as early as a stable bootable build exists. Record CPU frame time, GPU frame time, memory, I/O, audio underruns and worst-case spikes.
- Use fixed benchmark scenes and repeatable capture scripts; report median, p95 and worst frame times rather than a single FPS number.
- Add watchdogs, crash dumps, symbolized guest traces, structured logs and reproducible test saves.
- CI should build, run host unit tests, run static analysis, inspect XEX2, execute Xenia smoke tests and package only after all gates pass. Physical-console acceptance remains a separate required gate.

## 5. Stronghold-specific engineering sequence

1. **Evidence freeze:** pin original PE32 and all asset manifests; collect exact import table, sections, relocations, TLS, exception metadata and API call traces.
2. **Crash isolation:** inspect disassembly of `0x0053F3E0`; reconstruct the actual CRT handler contract; write a minimal reproducible SEH test; fix only what evidence proves.
3. **Indirect-call closure:** resolve the 627 known sites and discover dynamic targets with runtime tracing; reject unknown targets.
4. **Runtime foundation:** finish the exact Win32/HLE subset, TLS, heap, critical sections, threads, timing and full SEH dispatch/unwind.
5. **Boot-to-menu:** achieve stable guest startup, initialization, window/event flow and visible UI in Xenia; compare to reference captures.
6. **Renderer:** complete DirectDraw surface semantics and Xenos presentation; validate palettes, blits, clipping, scaling and UI.
7. **Audio and controller:** integrate tested audio and full gamepad input.
8. **Gameplay vertical slice:** one campaign mission from start through construction, economy, units, combat, AI, save/load and completion.
9. **Content integration:** mount the full original corpus, validate all campaigns/maps/assets, and integrate Russian V3 overlays.
10. **Performance and compatibility:** profile, optimize hotspots, test long sessions, edge cases and save compatibility.
11. **Release engineering:** deterministic build, XEX2 inspection, complete GameData, manifests and hashes, Aurora-ready folder, install instructions and rollback.
12. **Acceptance:** Xenia regression plus physical Freeboot/RGH/JTAG testing; only then label a build playable/release.

## 6. Explicitly rejected shortcuts

- No 1 MB placeholder, launcher-only output, empty shell, asset viewer or diagnostic renderer presented as a game port.
- No wholesale substitution of another game's engine or assets.
- No wholesale replacement of Xbox-specific scripts/resources with PC/Steam variants.
- No silent HLE stubs, fabricated API success, unverified exception-handler shortcuts or speculative patches.
- No deleting original content merely to hit an arbitrary package size.
- No claiming Xenia success, physical-console success, 1080p, full Russian coverage or playable release without corresponding test evidence.
- No publishing proprietary game archives or extracted copyrighted payloads in the public repository.

## 7. Immediate next actions

1. Check the latest CI runs after commit `ddd2874...`; distinguish queued, running, passed, failed and skipped jobs.
2. Retrieve and inspect the new disassembly artifact for `0x0053F3E0`. If artifact bytes are inaccessible through the connector, add a text summary to the workflow log/artifact rather than guessing.
3. Reproduce the SEH crash with a focused guest test and compare the handler's actual instructions to the current dispatcher contract.
4. Build a machine-readable import/API inventory and rank missing APIs by startup reachability.
5. Start the 627-site indirect-call evidence ledger; instrument dynamic call targets and resolve high-frequency/startup paths first.
6. Expand the Reddit port survey with verified repository-level audit records. The discovery list is not yet a completed technical audit.
7. Keep the complete ~800 MB source asset corpus privately pinned and manifest-verified; configure CI access without exposing proprietary data.

## 8. Acceptance status

**Current:** diagnostic native XEX2 and experimental PCRecomp compile/link milestones exist. A real runtime crash is known and unresolved. Full game content integration, gameplay, audio, controller, complete renderer, performance, localization acceptance and physical console testing remain outstanding.

**Release label permitted now:** engineering prototype / diagnostic build only.  
**Release label not permitted now:** full port, playable release, final release, 100% compatible.


## 9. Live investigation update — CRT handler disassembly and CI (2026-12-09)

The `pcrecomp-final-instruction-context` workflow completed successfully (run `48144553725`, job `147754894641`). It extracted the exact owner-locked PE32 and decoded the target `0x0053F3E0`; artifact `16208747387` was uploaded. The decoded instruction sequence begins:

```asm
0053F3E0  sub esp, 0x14
0053F3E3  push ebx
0053F3E4  mov ebx, dword ptr [esp + 0x20]
0053F3E8  push ebp
0053F3E9  push esi
0053F3EA  mov esi, dword ptr [ebx + 8]
0053F3ED  xor esi, dword ptr [0x0063E8C0]
0053F3F3  push edi
0053F3F4  mov eax, dword ptr [esi]
0053F3F6  cmp eax, -2
0053F3F9  mov byte ptr [esp + 0x13], 0
0053F3FE  mov dword ptr [esp + 0x18], 1
0053F406  lea edi, [ebx + 0x10]
0053F409  je 0x0053F418
0053F40B  mov ecx, dword ptr [esi + 4]
0053F40E  add ecx, edi
```

This confirms that the handler derives a cookie-protected pointer from the frame field at `[ebx+8]`, XORs it with the global cookie at `0x0063E8C0`, then dereferences the decoded pointer. It does **not** yet prove why the guest faults: the exact runtime values of `ebx`, frame field, cookie, decoded `esi`, guest-memory mapping and generated PPC memory access must be correlated at the faulting instruction. Do not patch the handler or weaken cookie checks until that evidence is captured.

Immediate diagnostic improvement: add a narrowly scoped trace at the guest handler entry and immediately before the dereference, recording the raw frame field, cookie, decoded pointer, mapped guest range, memory permissions, handler arguments and guest PC. Then compare the translated block and memory fault mapping to the original x86 instruction semantics. Add a synthetic test with a valid cookie-protected frame and a second fail-closed invalid-cookie case.

Latest observed Actions state during this update:
- Fast Track run `48145595433`: source archive lock PASS; host GM1/MAP fixture and Aurora packager smoke PASS; Gate-A host/XEX2 build still in progress; private-asset Gate-B and G3 checks skipped because private asset CI inputs are not configured.
- The latest run for the then-current main commit `4640a8540ea1bacea06f98c8fbf04333c1dbfd70` was queued/pending when checked; no result should be inferred.
