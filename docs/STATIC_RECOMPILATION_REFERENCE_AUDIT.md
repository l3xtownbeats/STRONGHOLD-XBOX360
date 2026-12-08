# Static PC executable recompilation reference audit

Date: 2026-12-05  
Target: Stronghold HD PC x86 -> Xbox 360 Xenon/PowerPC  
Status: feasibility reference inspected; no third-party code or generated game code copied.

## 1. Newly inspected reference

Repository: https://github.com/phys-winner/pc_decomp_strhld  
Inspected immutable revision: `3fac0075033415ba624f0e4ca87207605295a170`  
License: repository declares GPL-3.0-or-later (GitHub repository metadata also reports GPL-3.0).  
Related pinned lifter: `sp00nznet/pcrecomp` revision `904ac3129d0c9d05efbeec19a1dce6abbe7f5d26` (as recorded by the reference project's README).

The reference project describes a working architecture for Stronghold HD, Crusader HD and Crusader Extreme on Android ARM64: it lifts original PC x86 executables and Miles/Bink DLLs to generated C, then compiles those sources with the Android NDK. It retains original game logic and renderer code rather than replacing the game with a new RTS simulation. Original executables, generated C and proprietary assets are excluded from that public repository; a user must provide exact original game inputs.

The inspected implementation includes:
- `tools/lift.py`: SHA-256 verification of original EXE/DLL inputs, PE analysis, function discovery, catalog/seed closure, code emission and edition dispatch generation.
- `tools/lift_core.py`: bounded x86 disassembly, function/call-graph closure, C lifting, explicit traps for unsupported instructions, exception-continuation handling and generated dispatch tables.
- `config/inputs.json` and `config/seeds.json`: exact binary identity and manually supplied function-entry seeds.
- `tools/map_hooks.py`: edition-specific function-address hooks that redirect original map encode/decode calls to native implementations.
- `tools/original_hooks.py`, `tools/renderer_hooks.py`, `tools/audio_hooks.py`: address-specific adaptation boundaries around original engine functions and platform libraries.

The reference's own latest commit message reports that the native host sources and APK were validated, but also records outstanding Python test failures and no device installation in that session. Its README explicitly says full campaigns, every map, prolonged sessions and maximum army sizes have not been exhaustively tested. This is evidence of a substantial implementation and a viable technical method, not proof of complete game compatibility.

## 2. Relevance to Xenon

This changes the technical assessment: a native Xbox port does not necessarily need a newly authored RTS engine. A potentially much higher-fidelity route is to lift the exact Stronghold HD x86 executable to C and cross-compile the guest logic for Xenon, then replace/adapt the Windows, graphics, audio, input, filesystem and video host boundaries.

However, Android ARM64 success does not make its generated C directly Xbox-ready. The following work is mandatory before adopting the method:

| Gate | Android reference evidence | Xenon requirement |
|---|---|---|
| Input identity | Exact EXE/DLL SHA-256 allowlist | Obtain and hash the exact Stronghold HD executable and all required DLLs; confirm edition/language/version |
| Lifter reproducibility | Pinned pcrecomp revision and scripts | Reproduce generated C from the exact target EXE; pin toolchain and record complete manifests |
| Guest CPU model | Generated C emulates x86 registers, flags, memory and control flow | Audit guest ABI, x87/SSE, atomics, exception paths, memory model and 32-bit pointer assumptions on PPC |
| Compiler | Android NDK ARM64 | Compile the generated C with the pinned Xenon/XDK C compiler; resolve unsupported C constructs and ABI assumptions |
| Imports / host | Android Win32 compatibility layer plus Miles/Bink host modules | Implement required Win32, Miles, Bink and OS imports using Xbox-native APIs and bounded Nt* I/O |
| Graphics | Original RGB565 buffers and original software rasterizers connected to GLES | Prove framebuffer/presentation path on Xenos; preserve original rasterizer semantics and validate scaling/format |
| Runtime | Per-edition guest state and dispatch | Xenon memory/stack/thread integration, exception/trap reporting, save path and deterministic shutdown |
| Validation | Android host/device checks described by reference | Host differential tests, XEX build, Xenia execution, then physical Freeboot/RGH test |

The generated C may be compilable on PPC while still executing an x86 guest model. This must not be confused with recompiling the original game as native PowerPC instructions. The Xbox process would contain PPC machine code implementing the lifted x86 guest semantics plus native host services.

## 3. Decision for this repository

Do not replace the current project with a guessed engine and do not copy the Android port's generated or address-specific code. Treat the reference as the leading architecture candidate for preserving original Stronghold gameplay.

Before implementation, perform a private-input feasibility spike:
1. Obtain the exact legally owned Stronghold HD executable and its required DLLs; hash each file and compare against known version/language identities. The reference's published Stronghold HD EXE SHA-256 is `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede`; a mismatch means the reference's address seeds/hooks cannot be reused without a new analysis.
2. Pin the lifter and reproduce its function catalog and emitted C from that exact binary.
3. Produce a machine-readable report: functions found/emitted, rejected entries, trap-bearing bodies, imports, unresolved indirect calls, x87/SSE instruction coverage, global dispatch coverage, binary SHA-256 and tool revisions.
4. Cross-compile a small, representative set of lifted functions with the actual Xenon compiler. Include integer arithmetic/flags, memory access, calls, switch/jump tables, x87/SSE edge cases and exception paths.
5. Only after that succeeds, scope the full Xenon guest runtime and native import shims. Keep the existing K4 diagnostic XEX separate; it is not the lifted game.

## 4. Explicit non-claims

- No original Stronghold executable or proprietary game asset was accessed by this audit.
- No generated C from the reference project was copied or included.
- No Xbox PPC executable was produced by this audit.
- No original gameplay, campaign, rendering, audio or physical-console execution is claimed.
- The current controller, MAP parser/projection and K4 diagnostic work remains useful infrastructure, but it is not a substitute for the original game runtime.

## 5. References

- Static recompilation project: https://github.com/phys-winner/pc_decomp_strhld
- Inspected revision: https://github.com/phys-winner/pc_decomp_strhld/commit/3fac0075033415ba624f0e4ca87207605295a170
- Pinned lifter: https://github.com/sp00nznet/pcrecomp
- Existing Xenon diagnostic and integration work: this repository's `xbox360/` and Fast Track workflow.
