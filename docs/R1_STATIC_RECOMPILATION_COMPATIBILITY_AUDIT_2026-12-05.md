# R1 — Stronghold HD static-recompilation compatibility audit

**Date:** 2026-12-05  
**Target:** Xbox 360 Xenon / PowerPC, XEX2, Freeboot/RGH/JTAG  
**Project:** `l3xtownbeats/STRONGHOLD-XBOX360`  
**Status:** SOURCE-BACKED AUDIT COMPLETE; HD executable lock and PPC recompilation backend remain BLOCKED.

## Executive decision

The public `phys-winner/pc_decomp_strhld` project is a valuable reference for recovering Stronghold's original engine, but it is **not an Xbox 360 port and cannot be dropped into this repository as a ready-made PPC engine**.

Its own README identifies the product as native Android ARM64 ports. It generates C from the original x86 executables with pcrecomp and builds those sources with the Android NDK. Its `port.example.json` explicitly targets `Android ARM64, native AOT with Win32 HLE`. That host layer and build target are not the Xbox 360 XDK/Xenon target.

The project locks its Stronghold HD executable to SHA-256:

`8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede`

The user's audited Stronghold HD archive records a different PC `Stronghold.exe` build (2,787,616 bytes); the available source audit does not establish that its SHA-256 matches the upstream lock. Therefore no upstream generated C, function addresses, compatibility deltas, or executable-specific lift output may be treated as compatible until the exact binary identity is proven.

## Verified upstream facts

- Upstream repository: `phys-winner/pc_decomp_strhld`, default branch `main`.
- Its README states that original EXEs, DLLs, assets and generated game C are excluded from version control; users provide their own game installations.
- Stronghold HD input is locked by the SHA-256 above in `config/inputs.json`.
- The build pins pcrecomp to commit `904ac3129d0c9d05efbeec19a1dce6abbe7f5d26`.
- The build script invokes `python tools/lift.py ... stronghold` to generate C and dispatch tables.
- The configured target is Android ARM64 with a Win32 HLE layer.
- The upstream project explicitly notes that unsupported x86/x87 paths may trap and that full campaigns, every map and prolonged sessions have not been exhaustively tested.

## Consequences for this Xbox 360 port

1. **Do not copy the upstream APK or ARM64 shared libraries.** They are wrong-architecture artifacts.
2. **Do not reuse its generated Stronghold C until the supplied HD EXE hash matches the locked executable.** Matching product/version labels are insufficient.
3. **Do not assume the Android Win32 HLE is portable to Xenon.** Every required Win32 API must be mapped to an Xbox 360 implementation or a deliberate compatibility shim.
4. **Do not claim pcrecomp already emits Xbox 360 PowerPC.** The inspected upstream build documents Android NDK output, not XDK/PPC output.
5. The Xbox project must keep its own pinned XSDK build and XEX2 packaging path. The current diagnostic XEX is not the lifted Stronghold engine.

## R1 gate checklist

| Gate | Required evidence | Status |
|---|---|---|
| R1.1 — identify exact HD EXE | SHA-256 and size of the user's selected `Stronghold.exe` | OPEN |
| R1.2 — compare to upstream lock | Exact SHA-256 equality or a documented, independently verified build-specific profile | BLOCKED |
| R1.3 — pin lifter source | pcrecomp commit and complete dependency lock | UPSTREAM PIN IDENTIFIED; PPC support unproven |
| R1.4 — audit generated C portability | inventory x86/x87 helpers, Win32 imports, calling conventions, TLS, SEH, memory and thread assumptions | OPEN |
| R1.5 — Xenon ABI/runtime layer | map only verified imports to XDK/Xenon implementations; no guessed APIs | OPEN |
| R1.6 — native PPC proof | compile a minimal lifted function and verify output/ABI on Xenia, then hardware | OPEN |

## Next engineering action

Obtain the exact `Stronghold.exe` from the user's HD installation/archive and compute SHA-256. If it equals the upstream lock, run the pinned lifter in a reproducible private workspace and inventory its generated C before adapting the host layer. If it differs, first identify the exact executable build and derive a separate, evidence-backed lift profile; do not normalize or patch the EXE speculatively.

In parallel, inspect pcrecomp's emitted C and dispatch ABI to determine the smallest PPC backend/compatibility work. A successful XEX link alone is not acceptance: at least one original engine function must execute with a verified input/output trace before this gate can be called passed.

## Source references

- `https://github.com/phys-winner/pc_decomp_strhld`
- `https://github.com/sp00nznet/pcrecomp`
- Xbox project build contract: `README.md` in this repository.

No proprietary executable, DLL, game assets, generated game C, or private source payload is included in this report.
