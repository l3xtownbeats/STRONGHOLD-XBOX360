# Stronghold HD native recompilation — execution plan

Date: 2026-12-08  
Target: Xbox 360 Xenon / PowerPC, xSDK XEX2  
Decision: preserve and execute the original Stronghold HD engine; do not replace it with a newly authored RTS.

## 1. Reference implementation reviewed

Inspected `phys-winner/pc_decomp_strhld` at immutable upstream tree `3fac0075033415ba624f0e4ca87207605295a170`.

That project demonstrates the relevant end-to-end method:
- recover original x86 functions from the PC PE;
- statically lift original game, Miles and Bink code to C with pinned `sp00nznet/pcrecomp`;
- compile the generated C for the target CPU;
- provide a Win32/platform compatibility host;
- keep the original map and sprite rasterizers and present their RGB565 output through the platform renderer;
- retain original game input semantics while adapting touch, mouse and gamepad.

This is the best reference for preserving Stronghold's actual engine. It is not a drop-in Xbox port: its shipped target is Android ARM64, its host APIs are Android/Linux, and generated game C plus proprietary inputs are intentionally excluded.

## 2. Critical binary identity check — do not reuse wrong lifts

The user's HD source executable is pinned in this repository as:
- 2,787,616 bytes
- SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`
- PE32/i386, ImageBase `0x00400000`, entry VA `0x005394D4`.

The Android reference currently pins its Stronghold HD executable as:
- SHA-256 `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede`
- 4,755,456 bytes.

These are different executable builds. Therefore **do not copy the reference's Stronghold function catalog, address seeds, generated C, binary hooks, or assumptions about import addresses**. Re-run discovery and lifting on our exact hash. General algorithms and architecture may be studied; address-specific work must be independently verified against our PE.

The reference repository declares GPL-3.0-or-later. Its pcrecomp dependency is separately pinned under MIT. Any future code reuse must preserve the correct upstream license and notices; this plan does not copy Android host source.

## 3. Production architecture

Keep the existing production foundations:
- pinned xSDK and XEX2 build;
- direct Xenos presentation path;
- bounded guest address-space and memory APIs;
- PE32 image loader and IAT/import audit;
- x86 CPU state, flags, call/return and guest-VA dispatcher;
- Win32 HLE registry/runtime and existing DirectDraw adapter;
- original HD data pipeline and Aurora staging.

Use pcrecomp's **explicit CPU-state lifter** as the code-generation basis, with the repository's Xenon-safe patch and bounded guest-memory ABI. Do not use the stock pcrecomp runtime unchanged: its generic memory model and floating-point assumptions are not the Xenon runtime contract.

The Xbox executable will be PPC machine code implementing the original x86 guest semantics, plus native Xbox platform services. This is static recompilation, not execution of raw x86 bytes and not a full instruction interpreter.

## 4. Execution sequence

### P0 — exact executable catalog
1. Make the exact HD executable available to the private build runner without committing it to the public repository.
2. Verify size and SHA-256 before analysis.
3. Run pinned pcrecomp PE analysis and recursive-descent function discovery.
4. Add verified entry seeds only where disassembly evidence supports them.
5. Emit a catalog, bounds file, CFG/reachability report, unsupported-instruction report and manifest tied to the exact executable hash.
6. Measure coverage and unresolved indirect branches; catalog size alone is not proof of complete control-flow recovery.

### P1 — generated-C bridge
1. Drive `lift32_cpu_xenon.py` from the exact catalog.
2. Route every guest memory operation through `StrongholdGuestMemory`; no guest VA may be cast to a host pointer.
3. Preserve x86 register/flag, stack, call/return, FS/TIB, x87, SSE/MMX and exception semantics. Unsupported operations trap with guest EIP and instruction bytes.
4. Compile generated C as PPC using the pinned xSDK compiler.
5. Differential-test generated functions against the original x86 executable using Unicorn/reference traces; cover registers, EFLAGS, memory, stack cleanup, floating-point state and faults.
6. Register only verified generated functions in the existing guest-VA dispatch table.

### P2 — original startup path
1. Close the entry-point dependency closure, including all reachable direct calls and proven indirect targets.
2. Implement only imports reached on this startup path, with exact Win32 contracts.
3. Implement the required SEH/TLS/loader behavior; never replace unsupported exception handling with no-op success.
4. Run the guest entry point and capture a repeatable startup trace.
5. Gate: verified transition through initialization to the first original game window/frame.

### P3 — preserve original rendering and media
The reference's strongest lesson is that the original software rasterizers can be retained. First preserve original Stronghold rendering semantics and route the original framebuffer (including RGB565/palette behavior) into Xenos presentation. Use the existing direct-Xenos path as the production presenter. Compare frames against a host reference before replacing any original rasterizer with GPU-native drawing.

Complete DirectDraw surfaces, lock/unlock, blit, stretch, palette and colour-key behavior only to the extent demonstrated by this exact executable's call sites. Analyze actual Miles/Bink imports and supplied DLL identity before choosing adapters. Do not assume the reference DLL hashes match our private files.

### P4 — playable mission
Load the actual HD Mission 1 data through the original engine path. Validate terrain, sprites, UI, camera, unit selection, orders, construction, economy, AI, save/load and Russian localization against original behavior. Connect Gamepad V6 semantic actions to the original engine's mouse/UI/action entry points; do not substitute a separate synthetic RTS simulation.

### P5 — performance and release
Measure CPU/GPU frame time, memory, map load, large army behavior and long sessions on Xenia for diagnostics and physical RGH/JTAG hardware for acceptance. Keep 720p as baseline and 60 FPS as a measured target. Validate Aurora HDD/USB layout only after the actual game loop works.

## 5. Immediate engineering priority

The next implementation milestone is **not more renderer polish or a new simulation**. It is a reproducible, hash-locked pcrecomp catalog and first generated-C function from our exact `90436b...` executable, followed by its PPC build and differential test. Then expand the same pipeline by reachable dependency closure from `0x005394D4`.

## 6. Truth gates

- Reference Android APK success is not Xbox 360 success.
- A pcrecomp function catalog is not proof that all code was recovered.
- A host differential test is not a Xenon execution test.
- A successful XEX link is not proof that Stronghold.exe ran.
- A rendered map preview is not a playable Mission 1.
- Release requires original game startup, mission gameplay, controller-only play, save/load, Russian UI and physical RGH/JTAG acceptance.

No proprietary EXE, DLL, generated game C or original game assets are committed by this plan.
