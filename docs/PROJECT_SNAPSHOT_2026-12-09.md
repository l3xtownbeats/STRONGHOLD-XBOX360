# STRONGHOLD HD → XBOX 360 FREEBOOT
## Public engineering snapshot — 9 December 2026

**Repository:** [l3xtownbeats/STRONGHOLD-XBOX360](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360)  
**Branch:** `main`  
**Current source HEAD:** [`e11532ef80cb9ac019e62c24742681bf5fcd01b7`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/commit/e11532ef80cb9ac019e62c24742681bf5fcd01b7)  
**Latest successful build/test baseline:** [`6b01b236937f6f3fcc929d408570de7407fb5799`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/commit/6b01b236937f6f3fcc929d408570de7407fb5799)

> The port has not achieved a complete playable release. Build, host-test and isolated guest-closure evidence must not be described as original-game runtime or physical-console acceptance.

## 1. Latest CI status

### Fast Track #5808 — SUCCESS

[Workflow run](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346004263)

- Owner-authorized 73-archive source identity lock: PASS.
- SMOKE FIRST host fixtures and Aurora packager contract: PASS.
- GATE-A host tests: PASS.
- GCC static analysis `-fanalyzer`: PASS.
- R101 source-level NAND/flash safety gate: PASS.
- Pinned XSDK compiler/toolchain checks and native Xenon XEX2 build: PASS.
- Real-asset GATE-B and G3 private pixel comparison: SKIPPED.
- Xenia Canary, PREP-RELEASE, release lock, binary upload and publishers: SKIPPED.

### Mission 1 build #836 — SUCCESS

[Workflow run](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346005019)

The native Xenon build job completed successfully on the same source baseline. This is a build result, not a physical Xbox launch or full campaign execution.

### Current HEAD checks

- [Fast Track #5809](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346425118): IN PROGRESS on `e11532e`.
- [Mission 1 #837](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346425555): IN PROGRESS on `e11532e`.
- [Full Closure #603](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346004746): IN PROGRESS on `6b01b23`.

Do not promote any in-progress run to PASS before GitHub reports a completed successful result.

## 2. Latest CRT initializer / indirect-call evidence

The original Stronghold PE32 contains a runtime-driven C++ initializer table:

- Table start: `0x0055231C`.
- First callable slot: `0x00552320`.
- Exclusive end: `0x00552728`.
- 259 DWORD slots total; first slot is a null sentinel.
- 258 unique callable function roots.
- SHA-256 of exact table bytes: `f3855469de7f8df92253aad86c6e5c21b215b4f2bac70921ec0ad3c4f06fb03c`.

Full Closure run #598 reached the C++ initializer loop. Target `0x00550E66` returned normally; the next target `0x00550E88` stopped the guest dispatcher with exception `0xE0000003`.

[Full Closure run #598 — runtime trace](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48344488822)

Mainline fixes:
- [`2ad5bd2`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/commit/2ad5bd276a1b10521504cabeaab9d0ea3e3a4e9c) separates the 258 C++ initializer roots from the two delay-load dispatch roots.
- [`6b01b23`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/commit/6b01b236937f6f3fcc929d408570de7407fb5799) fixes the test's runtime-dispatch section boundary.
- [`e11532e`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/commit/e11532ef80cb9ac019e62c24742681bf5fcd01b7) records the current REV.14 execution evidence in the status journal.

This does not prove the full initializer table is closed. WinMain, stable game loop, original gameplay frame, and the next runtime target remain open.

## 3. Latest host gameplay bridge evidence

The earlier map-overview and camera-recenter host callback tests remain in mainline history. Newer closure changes classify original CRT callback roots separately from delay-load dispatch roots. Passing host tests validate those contracts only; they do not prove original guest gameplay callbacks are connected.

## 4. Original HD source corpus

The 9 December source audit reports:
- 2,913 files / 815,099,160 extracted bytes from the original 23-volume HD archive;
- 104/104 MAP files passed the production parser and decoded-section CRC/schema checks;
- 180/180 GM1 and 527/527 TGX files passed full decode;
- 53,986 GM1 table entries validated;
- 2,874 `sh.tex` records decoded across 249 sections; 2,759 contain Cyrillic;
- 1,933 WAV headers validated; 95 BIK streams inspected; 41 RAW music files matched to the PE.

These are corpus/decoder results. They do not prove full Russian screen coverage, audio/video playback, campaign execution or physical-console stability.

Detailed report: [HD original asset corpus audit](HD_ORIGINAL_ASSET_CORPUS_AUDIT_2026-12-09.md).

## 5. Target and architecture

- Stronghold HD / Stronghold (2001), full original game target.
- Xbox 360 Freeboot / RGH / JTAG; Aurora folder deployment.
- Native Xenon PowerPC XEX2 and Xenos graphics.
- PCRecomp plus a bounded x86 guest runtime and evidence-backed Win32/CRT HLE.
- 1280×720 internal display target; hardware-scaled output is not a native 1080p rendering claim.
- Contextual Xbox RTS controller layer; complete original-game callback integration remains open.
- Preserve the original content corpus; public packages exclude the original proprietary data.

## 6. Release availability

The newest published release found on 9 December remains the diagnostic tag `pre-4464-f8636dcf6126b0883c807a5f859d215f626f8dc2`, published 6 December.

- [Download StrongholdHD-DIAG-pre-N.zip](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases/download/pre-4464-f8636dcf6126b0883c807a5f859d215f626f8dc2/StrongholdHD-DIAG-pre-N.zip)
- ZIP size: 344,104 bytes.
- SHA-256: `e5c1b2cbb2d27935515f9d96e2fc484f9d16a66f81443db3d9901f7d692adcac`.

This is an older diagnostic pre-release, not the current `main` build and not a complete playable game. It contains project XEX2 files and documentation only; original game data is excluded. No new binary was published from Fast Track #5808 or Mission 1 #836.

## 7. Remaining acceptance work

1. Close the complete indirect CALL/JMP, IAT, vtable, callback, CRT initializer table and SEH control flow.
2. Prove original PE32 entry → CRT → WinMain → stable game loop.
3. Produce a real original-game frame through DirectDraw/Xenos.
4. Validate menus, campaign, construction, economy, units, pathfinding, combat and AI.
5. Integrate and validate audio, video, controller, saves and full Russian UI.
6. Complete Xenia functional validation, physical Freeboot/RGH/JTAG first boot, visual checks and long-session soak.
7. Publish only after the release gates pass. Keep original game data out of public release archives.

The machine gate ledger remains `gates.status`. It is authoritative and remains fail-closed; this document does not promote any gate.

## 8. Project links

- [Main branch](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/tree/main)
- [Actions](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions)
- [Releases](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases)
- [Porting status](PORTING_STATUS_XBOX360.md)
- [First-boot checklist](FIRST_BOOT_ACCEPTANCE.md)
