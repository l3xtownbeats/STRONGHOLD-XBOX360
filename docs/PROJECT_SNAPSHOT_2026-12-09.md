# STRONGHOLD HD → XBOX 360 FREEBOOT
## Current public project snapshot — 2026-12-09

**Repository:** [l3xtownbeats/STRONGHOLD-XBOX360](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360)  
**Branch:** `main`  
**Latest observed commit:** [`35e71b9b267250f32c30c8132422c7e642dae696`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/commit/35e71b9b267250f32c30c8132422c7e642dae696)

> This is a development port. A full playable Xbox 360 release has not been achieved. Build success, host tests, asset decoding and package staging are not substitutes for original-game runtime or physical-console acceptance.

## 1. Latest CI state

| Workflow | Run | State | Verified scope |
|---|---:|---|---|
| Build Stronghold Xbox 360 Mission 1 | [#816](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48340479886) | **SUCCESS** | R101/runtime-contract checks, pinned toolchain verification, native Xenon XEX2 build and Aurora folder package assembly. |
| Stronghold Xbox 360 Fast Track | [#5788](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48340480403) | **IN PROGRESS at snapshot time** | No pass is claimed until the run completes successfully. |

Mission 1 run #816 had one successful build job. XEX2 compilation and Aurora folder assembly completed. The XEX/symbol upload step was skipped. The run exposed **no downloadable workflow artifacts**. Therefore it does not provide a public download URL or an official release binary.

## 2. Latest mainline change

Commit `35e71b9` adds regression coverage for:
- map-overview action routing through the menu host callback;
- camera-recenter dispatch through the supplied native gameplay host callback;
- correct delivered/unsupported action accounting;
- partial status when the required camera callback is absent.

This is host-side bridge-contract coverage. It does not prove that the original Stronghold guest runtime has connected the callback or that camera recentering works in a live game session.

Immediately preceding mainline commits added the native camera-recenter callback and routed map-overview/camera-recenter actions. Preserve these changes; do not redo already merged work.

## 3. Verified original source corpus

The 2026-12-09 HD corpus audit records:
- 2,913 files / 815,099,160 extracted bytes from the original 23-volume HD archive;
- 104/104 MAP files passed the current production parser and decoded-section CRC/schema checks;
- 180/180 GM1 and 527/527 TGX files passed full decode;
- 53,986 GM1 table entries validated;
- 2,874 `sh.tex` localization records decoded across 249 sections; 2,759 contain Cyrillic;
- 1,933 WAV headers validated; 95 BIK streams inspected; 41 RAW music files matched to the PE.

Runtime use is a separate acceptance boundary: audio/video playback, full Russian screen coverage, campaign execution and full-game rendering remain open.

Detailed report: [HD original asset corpus audit](HD_ORIGINAL_ASSET_CORPUS_AUDIT_2026-12-09.md).

## 4. Architecture and target

- Original target: Stronghold HD / Stronghold (2001), full game.
- Console: Xbox 360 Freeboot / RGH / JTAG; Aurora deployment.
- Executable: native Xenon PowerPC XEX2.
- Graphics target: Xenos; 1280×720 internal render target with hardware-scaled output where supported.
- Runtime direction: original PE32/x86 guest through PCRecomp, bounded guest runtime and evidence-backed Win32/CRT HLE.
- Input: Xbox controller contextual RTS mapping; V8 controller core exists, but full original-game callback integration is not accepted.
- Preserve the original content corpus; no arbitrary campaign, map, UI, sound or video cuts.

## 5. Release lock and acceptance

**No official playable release is available.** The current repository's public-payload guard skips binary publication. GitHub Actions staging and metadata-only artifacts are not release downloads.

Remaining acceptance work includes:
1. PE32 entry → CRT → WinMain → stable original game loop.
2. Complete indirect control-flow and SEH/HLE runtime closure.
3. Original-game frame through DirectDraw/Xenos.
4. Functional menus, campaign, construction, economy, units, pathfinding, combat and AI.
5. Audio, video, controller, save/load and full Russian UI.
6. Xenia functional evidence, physical Freeboot/RGH/JTAG launch and long-session stability.
7. Complete Aurora-ready package with original user-supplied game data, manifest and hashes.

The authoritative detailed gate ledger remains `gates.status`; this snapshot does not change any gate or promote a milestone.

## 6. Official destinations

- [Repository](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360)
- [Main branch](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/tree/main)
- [CI run #816](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48340479886)
- [CI run #5788](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48340480403)
- [Official Releases page](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases)

**Release URL policy:** link to an actual downloadable asset only after GitHub confirms that the binary exists as a published release asset. Never fabricate a release link or present an Actions run as a download.
