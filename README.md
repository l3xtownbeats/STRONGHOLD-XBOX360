# STRONGHOLD HD — XBOX 360 FREEBOOT PORT

<p align="center">
  <img src="https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/40950/ss_83badf86ed9e82ed99ce0d9b0724f2a2b9e5abd1.1920x1080.jpg?t=1742480124" alt="Stronghold HD — 1920x1080 official Steam gameplay screenshot" width="100%">
</p>

<p align="center">
  <strong>THE ORIGINAL CASTLE-BUILDING RTS. RE-ENGINEERED FOR XENON.</strong><br>
  PC Stronghold HD → Xbox 360 Freeboot / RGH / JTAG
</p>

<p align="center">
  <img alt="Platform" src="https://img.shields.io/badge/PLATFORM-Xbox%20360-107C10?style=for-the-badge&logo=xbox">
  <img alt="Target" src="https://img.shields.io/badge/TARGET-Freeboot%20%2F%20RGH%20%2F%20JTAG-171717?style=for-the-badge">
  <img alt="Build" src="https://img.shields.io/badge/BUILD-XEX2-6D5DFB?style=for-the-badge">
  <img alt="Status" src="https://img.shields.io/badge/STATUS-IN%20DEVELOPMENT-F0A500?style=for-the-badge">
</p>

> **Image credit:** official Stronghold HD Steam Store gameplay screenshot, 1920×1080. This is original game artwork, not a capture of the Xbox 360 port.  
> **Project status:** active engineering development. This repository does **not** claim a complete playable release.

---

## THE PROJECT

A full-scope porting effort to bring **Stronghold HD / Stronghold (2001)** to the Xbox 360 homebrew environment. The goal is to preserve the original game—not replace it with a remake, stripped demo or asset viewer—and deliver a native Xbox 360 XEX2 with an Aurora-ready game-data layout.

| Target | Implementation direction |
|---|---|
| Console | Xbox 360 Freeboot / RGH / JTAG |
| CPU / GPU | IBM Xenon PowerPC / ATI Xenos |
| Executable | Native Xbox 360 XEX2 |
| Runtime | PCRecomp + bounded x86 guest runtime + Win32/CRT HLE |
| Display target | 1280×720 internal render; hardware-scaled output where supported |
| Input | Contextual Xbox 360 RTS controller layer |
| Localization | Russian resource integration; full screen coverage still open |
| Content | Preserve original campaigns, maps, graphics, UI, sound and video |

## LIVE ENGINEERING SNAPSHOT — 9 DECEMBER 2026

**Current source HEAD:** [`e11532e`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/commit/e11532ef80cb9ac019e62c24742681bf5fcd01b7).  
**Latest successful build/test baseline:** [`6b01b23`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/commit/6b01b236937f6f3fcc929d408570de7407fb5799).

| Workflow | Result | Verified scope |
|---|---|---|
| Fast Track #5808 | <img alt="success" src="https://img.shields.io/badge/SUCCESS-2ea44f?style=flat-square"> | Owner-authorized source-archive identity lock, host smoke/packager tests, host regression suite, GCC static analysis, R101 NAND/flash gate, pinned-XSDK and native XEX2 build passed. |
| Mission 1 #836 | <img alt="success" src="https://img.shields.io/badge/SUCCESS-2ea44f?style=flat-square"> | Native Xenon build job completed successfully on the same baseline. |
| Fast Track #5809 | <img alt="running" src="https://img.shields.io/badge/IN%20PROGRESS-orange?style=flat-square"> | Running against current HEAD `e11532e`; do not call it passed yet. |
| Mission 1 #837 | <img alt="running" src="https://img.shields.io/badge/IN%20PROGRESS-orange?style=flat-square"> | Running against current HEAD `e11532e`; do not call it passed yet. |
| Full Closure #603 | <img alt="running" src="https://img.shields.io/badge/IN%20PROGRESS-orange?style=flat-square"> | Experimental direct-call closure lift; not gameplay certification. |

- [Fast Track #5808 — SUCCESS](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346004263)
- [Mission 1 #836 — SUCCESS](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346005019)
- [Fast Track #5809 — current HEAD](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346425118)
- [Mission 1 #837 — current HEAD](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346425555)
- [Full Closure #603](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346004746)

**Release boundary:** the successful Fast Track #5808 skipped real-asset GATE-B/G3, Xenia Canary, release preparation, release lock, and both publishers. XEX upload is disabled in this public repository. No new Actions artifact or release was generated. A green build is not a playable-game or physical-console pass.

### Latest original-PE32 / CRT closure finding

The current CRT initializer model is now separated correctly from the two delay-load dispatch roots:

- The original PE contains a 259-slot C++ initializer table at `0x0055231C`, with one null sentinel and **258 unique callable roots**, ending at exclusive address `0x00552728`.
- Its byte range is locked to SHA-256 `f3855469de7f8df92253aad86c6e5c21b215b4f2bac70921ec0ad3c4f06fb03c`.
- The first table target `0x00550E66` executed successfully in Xenia Full Closure run #598. The next target `0x00550E88` then stopped guest dispatch with exception `0xE0000003`.
- [Full Closure run #598 — runtime trace](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48344488822)
- Commit [`2ad5bd2`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/commit/2ad5bd276a1b10521504cabeaab9d0ea3e3a4e9c) removes `0x00550E66` from the delay-load root list; the 258 C++ initializer targets remain in their own evidence-backed table. Commit [`6b01b23`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/commit/6b01b236937f6f3fcc929d408570de7407fb5799) repairs the corresponding regression test.
- The guest has **not** yet demonstrated completion of the full initializer table, WinMain, or the original game loop.

This remains an execution-closure milestone, not a finished game. The standard renderer XEX remains diagnostic; the latest unresolved runtime target is `0x00550E88`.

### Latest bridge and host-test coverage

The earlier map-overview and camera-recenter callback tests remain in the mainline history. Newer work focuses on the CRT C++ initializer table and correct classification of indirect runtime roots. Host-test success protects these contracts; it does not prove that the original campaign or simulation is running on console.

## ORIGINAL HD SOURCE CORPUS — AUDIT RESULTS

The 9 December corpus audit reports:

- **2,913 files / 815,099,160 bytes** extracted from the original 23-volume HD archive.
- **104/104 MAP** files passed production parser and decoded-section CRC/schema checks.
- **180/180 GM1** files and **527/527 TGX** files passed full decode in the audited corpus.
- **53,986 GM1 table entries** validated.
- Russian `sh.tex`: **2,874 records** decoded across 249 sections; **2,759 contain Cyrillic**.
- Audio/video inventory: **1,933 WAV** headers validated, **95 BIK** streams inspected, and 41 RAW music files matched to the PE.
- A separate video corpus contains 174 WebM files; Xbox runtime playback remains unverified.

These results establish source-corpus and decoder coverage only. They do not establish original campaign execution, full Russian screen coverage, sound/video playback or stable console gameplay.

Detailed evidence: [HD original asset corpus audit](docs/HD_ORIGINAL_ASSET_CORPUS_AUDIT_2026-12-09.md).

## PORT ARCHITECTURE

This is a hybrid **PCRecomp + bounded x86 guest runtime + native Xenon** architecture:

1. Analyse the original PE32/x86 executable and preserve its hash and guest address map.
2. Lift selected original x86 functions into C with PCRecomp.
3. Compile generated C for Xenon PowerPC using the pinned XSDK toolchain.
4. Maintain guest address space, CPU/ABI state, dispatch and evidence-backed Win32/CRT HLE.
5. Bridge original presentation and input paths toward Xenos and XAM/XInput.
6. Validate boundaries with deterministic host tests, Xenia evidence and physical hardware.

Automatic recompilation is not automatic compatibility. Indirect calls, SEH, Win32 semantics, DirectDraw behavior, audio/video, campaign logic and controller callbacks each require independent validation.

## CONTROLLER DIRECTION — V9

The implementation target is the mouse-memory V9 scheme documented in [GAMEPAD_CONTROL_V9.md](xbox360/GAMEPAD_CONTROL_V9.md), with implementation history in [GAMEPAD_CONTROL_JOURNAL.md](xbox360/GAMEPAD_CONTROL_JOURNAL.md).

The controller frame loop now applies saved digital remaps, per-stick tuning, precision mode, independent cursor/camera movement, Shift-additive selection, native mouse clicks, double-click events, and ten saved groups. The visible in-game Controls editor and several original-game action callbacks remain open; the original PE guest still has not reached a stable WinMain/game loop. This is not a claim of full controller-only gameplay acceptance.

## CONTROLLER DIRECTION

| Input | Intended action |
|---|---|
| Left stick | Cursor / focus movement |
| Right stick | Camera pan |
| A / B | Confirm / cancel |
| X | Context action |
| Y | Build / squad context |
| D-pad | Menu and category navigation |
| Triggers | Contextual mouse/action and zoom intents |
| Bumpers | Group cycling / camera modifier |
| Start / Back | Menu and pause/context actions |

The V8 controller core and host-side tests are present in the project history. Full original-game callback integration is not yet accepted.

## CURRENT BLOCKERS

The full port still requires evidence for:
- Original PE32 execution through CRT initialization, WinMain and a stable game loop.
- Complete indirect CALL/JMP, IAT, vtable, callback and jump-table closure.
- Exact Win32/CRT, TLS, threading, heap and SEH behavior.
- A real original-game frame through DirectDraw/Xenos.
- Campaign start, menus, construction, economy, units, pathfinding, combat and AI.
- Audio, video, save/load and complete Russian localization.
- Xenia functional validation, then physical Freeboot/RGH/JTAG testing and long-session soak.
- A complete Aurora package with user-owned original game data, manifests and hashes.

See [`PORTING_STATUS_XBOX360.md`](PORTING_STATUS_XBOX360.md) and [`gates.status`](gates.status) for the detailed evidence ledger. No existing game-code implementation is being represented as finished merely because the build succeeds.

## DOWNLOADS — AVAILABLE DIAGNOSTIC PRE-RELEASE

<details>
<summary><strong>StrongholdHD-DIAG-pre-N.zip — diagnostic XEX2 package (not a playable full game)</strong></summary>

- [**Download ZIP — 344,104 bytes**](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases/download/pre-4464-f8636dcf6126b0883c807a5f859d215f626f8dc2/StrongholdHD-DIAG-pre-N.zip)
- [Release page and attached assets](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases/tag/pre-4464-f8636dcf6126b0883c807a5f859d215f626f8dc2)
- SHA-256: `e5c1b2cbb2d27935515f9d96e2fc484f9d16a66f81443db3d9901f7d692adcac`
- Tag: `pre-4464-f8636dcf6126b0883c807a5f859d215f626f8dc2`
- Published: 6 December 2026.
- Source commit: `f8636dcf6126b0883c807a5f859d215f626f8dc2`.

This is the newest published release found on this repository as of the snapshot date, but it is an older diagnostic build—not the latest `main` commit, not v1.0 and not a complete game. It contains project XEX2 files and documentation only; original Stronghold data must come from the user's own lawful installation. Physical-console execution, full gameplay, campaign, audio and video remain unverified.

Checksum manifest: [RELEASE_ASSET_SHA256.txt](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases/download/pre-4464-f8636dcf6126b0883c807a5f859d215f626f8dc2/RELEASE_ASSET_SHA256.txt).

</details>

- [All GitHub Releases](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases)
- [Current CI runs](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions)

## BUILD FROM SOURCE

Requires the pinned XSDK checkout at `$HOME/xsdk` and configured `$XSDK_PREFIX`:

```sh
cmake -S xbox360 -B build-xbox360 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk-c-only.cmake" \
  -DXSDK_TOOLCHAIN="$XSDK_PREFIX" \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build-xbox360 --parallel "$(nproc)"
```

Compiler: `powerpc-xsdk-elf-gcc`. Do not substitute an unrelated Xenon compiler or an unpinned SDK.

## DEPLOYMENT AND SOURCE POLICY

The standard diagnostic XEX reads resources below `game:/GameData/`. Use the documented Aurora layout and supply original game resources from a legally owned installation. Public source and release packages exclude proprietary game archives and extracted payloads.

- No original game assets are bundled in the diagnostic ZIP.
- Preserve the full original corpus for the eventual port; convert only for verified target compatibility.
- Source/output hashes and reproducible manifests are required for converted content.
- **The port does not access NAND: neither reading nor writing. порт не обращается к NAND: ни чтение, ни запись.**
- The release lock remains fail-closed until gameplay and hardware acceptance requirements pass.

## PROJECT LINKS

- [Current project snapshot — 9 December 2026](docs/PROJECT_SNAPSHOT_2026-12-09.md)
- [Repository](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360)
- [Main branch](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/tree/main)
- [Actions / CI](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions)
- [Releases / diagnostic download](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases)
- [Porting status](PORTING_STATUS_XBOX360.md)
- [First-boot acceptance checklist](FIRST_BOOT_ACCEPTANCE.md)
- [Release installation guide](tools/release/README_INSTALL.md)

<p align="center">
  <strong>BUILD THE KEEP. HOLD THE LINE.</strong><br>
  <sub>Stronghold HD — community porting project for Xbox 360 Freeboot.</sub>
</p>
