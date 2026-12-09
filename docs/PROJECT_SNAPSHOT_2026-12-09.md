# STRONGHOLD HD → XBOX 360 FREEBOOT
## Public engineering snapshot — 2026-12-09

**Repository:** [l3xtownbeats/STRONGHOLD-XBOX360](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360)  
**Branch:** `main`  
**Latest source revision audited:** `35e71b9b267250f32c30c8132422c7e642dae696`

> Engineering status only. The repository has not achieved a complete playable PC-to-Xbox 360 Stronghold port.

## 1. Latest CI results

### Fast Track #5788 — SUCCESS

[Open workflow run](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48340480403)

- Owner-authorized 73-archive source identity lock: PASS.
- SMOKE FIRST host fixtures and Aurora packager contract: PASS.
- GATE-A host tests: PASS.
- GCC static analysis `-fanalyzer`: PASS.
- R101 source-level NAND/flash safety gate: PASS.
- Pinned XSDK compiler/toolchain checks and native Xenon XEX2 build: PASS.
- Xenia Canary in-job smoke step: SUCCESS; smoke evidence is not original-game gameplay acceptance.
- Experimental four-function startup slice: compile-only; explicitly not a release build.
- Real-asset GATE-B and G3 private pixel comparison: SKIPPED.
- XEX/log upload, PREP-RELEASE, Xenia full job, release lock and both publishers: SKIPPED.

### Mission 1 build #816 — SUCCESS

[Open workflow run](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48340479886)

- R101/runtime-contract checks: PASS.
- Pinned Xenon compiler and required XSDK library build: PASS.
- Native Stronghold XEX2 build: PASS.
- Aurora folder package assembly: PASS.
- XEX2/symbol upload: SKIPPED.

Neither run produced a downloadable Actions artifact. Do not use a green workflow page as a download link.

## 2. Latest mainline change

Commit `35e71b9` added host regression coverage for map-overview routing and camera-recenter callback dispatch. The test verifies delivered/unsupported action accounting and partial status when the host callback is absent.

This protects the native gameplay bridge contract; it does not prove that the original PC guest has connected these callbacks.

## 3. Source-corpus evidence

The 2026-12-09 HD corpus audit records:
- 2,913 files / 815,099,160 extracted bytes from the original 23-volume HD archive;
- 104/104 MAP files passed current production parser and decoded-section CRC/schema checks;
- 180/180 GM1 and 527/527 TGX files passed full decode;
- 53,986 GM1 table entries validated;
- 2,874 `sh.tex` records decoded across 249 sections; 2,759 contain Cyrillic;
- 1,933 WAV headers validated; 95 BIK streams inspected; 41 RAW music files matched to the PE.

Runtime use remains unverified for the original campaign, complete Russian screens, full DirectDraw/Xenos presentation, audio/video, input integration and save/load.

Detailed source evidence: [HD original asset corpus audit](HD_ORIGINAL_ASSET_CORPUS_AUDIT_2026-12-09.md).

## 4. Architecture and target

- Stronghold HD / Stronghold (2001), full original game target.
- Xbox 360 Freeboot / RGH / JTAG; Aurora folder deployment.
- Native Xenon PowerPC XEX2 and Xenos graphics.
- PCRecomp plus a bounded x86 guest runtime and evidence-backed Win32/CRT HLE.
- 1280×720 internal display target; hardware-scaled output is not a native 1080p rendering claim.
- Contextual Xbox RTS controller layer; complete original-game callback integration remains open.
- No arbitrary cuts to campaigns, maps, UI, graphics, audio or video in the final game corpus.

## 5. Release availability

The newest published release found on 9 December is the diagnostic tag `pre-4464-f8636dcf6126b0883c807a5f859d215f626f8dc2`, published 6 December.

- [Download StrongholdHD-DIAG-pre-N.zip](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases/download/pre-4464-f8636dcf6126b0883c807a5f859d215f626f8dc2/StrongholdHD-DIAG-pre-N.zip)
- ZIP size: 344,104 bytes.
- SHA-256: `e5c1b2cbb2d27935515f9d96e2fc484f9d16a66f81443db3d9901f7d692adcac`.

This is an older diagnostic pre-release, not the current `main` build and not a complete playable game. It contains project XEX2 files and documentation only; original game data is excluded. No new binary was published from Fast Track #5788 or Mission 1 #816.

## 6. Remaining acceptance work

1. Original PE32 entry → CRT → WinMain → stable game loop.
2. Complete indirect CALL/JMP, IAT, vtable, callback, jump-table and SEH closure.
3. Real original-game frame through DirectDraw/Xenos.
4. Functional menus, campaign, building, economy, units, pathfinding, combat and AI.
5. Audio, video, controller, saves and full Russian UI.
6. Xenia functional validation, physical Freeboot/RGH/JTAG launch and long-session stability.
7. Complete Aurora release with the user's original game data and verified manifests/hashes.

The machine gate ledger remains `gates.status`. This document records observed CI facts and does not change gate states or promote the release lock.

## 7. Project links

- [Main branch](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/tree/main)
- [Actions](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions)
- [Releases](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases)
- [Porting status](PORTING_STATUS_XBOX360.md)
- [First-boot checklist](FIRST_BOOT_ACCEPTANCE.md)
