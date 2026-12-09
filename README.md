# STRONGHOLD HD — XBOX 360 FREEBOOT PORT

<p align="center">
  <img src="https://images.launchbox-app.com/d9d7fb37-68c1-4b8d-b7c6-b6b83e681c21.jpg" alt="Stronghold HD — original in-game castle artwork" width="100%">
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

> **Project status:** active engineering development. This repository does **not** currently contain a complete playable release. The image above is original Stronghold game artwork, not a capture of the port running on Xbox 360.

---

## THE PROJECT

A full-scope porting effort to bring **Stronghold HD / Stronghold (2001)** to the Xbox 360 homebrew environment. The goal is to preserve the original game—not replace it with a remake, stripped demo, or asset viewer—and deliver a native Xbox 360 XEX2 with an Aurora-ready game-data layout.

The target platform is **Xbox 360 Freeboot / RGH / JTAG**. The project uses the Xenon PowerPC CPU, Xenos GPU, pinned XSDK toolchain, and a hybrid original-PC execution architecture.

### Project targets

| Area | Target |
|---|---|
| Original game | Stronghold HD / Stronghold (2001) |
| Console | Xbox 360 Freeboot / RGH / JTAG |
| Deployment | Aurora-compatible folder layout |
| Executable | Native Xbox 360 XEX2 |
| CPU | IBM Xenon PowerPC |
| GPU | ATI/AMD Xenos |
| Internal render target | 1280×720; hardware-scaled output where supported |
| Input | Xbox 360 controller, with contextual RTS controls |
| Language | Russian localization integration |
| Content policy | Preserve the complete original game corpus; no arbitrary content cuts |

## ENGINEERING SNAPSHOT — 9 DECEMBER 2026

The latest observed `main` commit is [`35e71b9`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/commit/35e71b9b267250f32c30c8132422c7e642dae696). The latest Mission 1 workflow on that commit completed successfully; the latest Fast Track workflow was still running when this snapshot was prepared.

| Check | Latest evidence | What it proves—and what it does not |
|---|---|---|
| Mission 1 build #816 | [SUCCESS](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48340479886) | Native Xenon XEX2 build and Aurora folder assembly passed. It is a development package, not proof of a playable full game. |
| Fast Track #5788 | [IN PROGRESS](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48340480403) | Do not treat this run as passed until GitHub reports a completed successful result. |
| Native gameplay bridge | Latest test commit [`35e71b9`](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/commit/35e71b9b267250f32c30c8132422c7e642dae696) | Host tests cover map-overview routing and camera-recenter callback dispatch. This validates the bridge contract, not original guest gameplay callbacks. |
| Original asset corpus | Audit reports: [HD corpus](docs/HD_ORIGINAL_ASSET_CORPUS_AUDIT_2026-12-09.md) | MAP/GM1/TGX source-format and decode checks passed for the audited corpus. |
| Physical Xbox 360 | Not yet accepted | No verified full-game Freeboot/RGH/JTAG gameplay or long-session console test is claimed. |

### Original asset corpus — verified decode coverage

- **104 / 104 MAP** files passed the current production parser and decoded-section CRC/schema checks.
- **180 / 180 GM1** files and **527 / 527 TGX** files passed full decode in the current audit.
- **53,986 GM1 table entries** were validated.
- Russian `sh.tex` parser: **2,874 records** decoded across 249 sections; **2,759 records contain Cyrillic**. Full in-game Russian coverage is still unverified.
- Audio/video inventory: **1,933 WAV** headers validated, **95 BIK** streams inspected, and 41 RAW music files matched to the PE. Runtime playback remains open.
- A separate video corpus contains 174 WebM files; that codec set is not yet validated for Xbox runtime playback.

These are source-corpus and decoder milestones. They do not prove that the original campaign, simulation, rendering, sound, or full UI work on console.

## HOW THE PORT WORKS

This is a hybrid **PCRecomp + bounded x86 guest runtime + native Xenon** architecture:

1. Analyse the original PE32/x86 executable and preserve its source hash and guest address map.
2. Lift selected original x86 functions into C with PCRecomp.
3. Compile the generated code for Xenon PowerPC with the pinned XSDK toolchain.
4. Maintain guest address space, CPU/ABI state, dispatch and evidence-backed Win32/CRT HLE.
5. Bridge original presentation and input paths toward Xenos and XAM/XInput.
6. Validate each boundary with host regression tests, CI evidence, Xenia and eventually physical hardware.

Automatic recompilation is not treated as automatic compatibility. Indirect calls, SEH, API semantics, DirectDraw behavior, campaign logic, audio and platform integration require their own evidence.

## CONTROLLER DIRECTION

The controller layer is designed around contextual RTS actions rather than a simple keyboard-to-button substitution:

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

The V8 controller core and host-side routing tests are present in the project history. **A fully connected original-game control loop is not yet accepted.** Unsupported or unconnected callbacks must remain visible as unsupported; a host test is not a gameplay claim.

## CURRENT BLOCKERS

The full port is still gated on evidence for:

- Original PE32 execution through CRT initialization, WinMain and a stable game loop.
- Complete indirect CALL/JMP, IAT, vtable, callback and jump-table closure.
- Exact Win32/CRT, TLS, threading, heap and SEH behavior.
- A real original-game frame through the DirectDraw/Xenos path.
- Campaign start, menus, construction, economy, units, pathfinding, combat and AI.
- Audio, video, save/load and complete Russian localization.
- Xenia functional validation, then physical Freeboot/RGH/JTAG testing and soak.
- A complete Aurora package containing the required original game data, with reproducible manifests and hashes.

See [`PORTING_STATUS_XBOX360.md`](PORTING_STATUS_XBOX360.md) and [`gates.status`](gates.status) for the detailed evidence ledger and acceptance boundaries.

## DOWNLOADS

**There is currently no official downloadable playable build.**

Mission 1 build #816 completed its build and Aurora-folder assembly steps, but the workflow returned **no downloadable artifact**. The public-repository binary-payload guard skipped the XEX/symbol upload. Do not mistake a successful CI build or a staged package for a published release.

- [GitHub Releases — official release destination](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases)
- [Mission 1 build #816 — CI record](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48340479886)
- [Fast Track #5788 — current CI run](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48340480403)

When an approved release asset is published, its exact file, version, SHA-256 and installation instructions will be listed here. No third-party mirrors are endorsed.

## BUILD FROM SOURCE

The reproducible console build requires the pinned XSDK checkout at `$HOME/xsdk` and the configured `$XSDK_PREFIX`:

```sh
cmake -S xbox360 -B build-xbox360 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk-c-only.cmake" \
  -DXSDK_TOOLCHAIN="$XSDK_PREFIX" \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build-xbox360 --parallel "$(nproc)"
```

Use the pinned `powerpc-xsdk-elf-gcc` toolchain. Do not substitute an unrelated Xenon compiler or an unpinned SDK.

## SOURCE AND RELEASE POLICY

- Public Git contains project code, tools, reports and documentation—not proprietary original game archives or extracted copyrighted payloads.
- Original game data must be supplied from a legally acquired source and verified against the project’s source-lock manifest.
- Keep the original game corpus intact; convert or repack only where target compatibility requires it, with source/output hashes and a reversible manifest.
- The release gate stays fail-closed until gameplay, packaging and hardware acceptance evidence is complete.
- The port does not access NAND: neither reading nor writing.
- порт не обращается к NAND: ни чтение, ни запись.
- The project does not access or modify console NAND/flash. The port does not access NAND: neither reading nor writing. порт не обращается к NAND: ни чтение, ни запись.

## PROJECT LINKS

- [Repository](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360)
- [Current branch: main](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/tree/main)
- [Actions / CI](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions)
- [Releases](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases)
- [Porting status](PORTING_STATUS_XBOX360.md)
- [First-boot acceptance checklist](FIRST_BOOT_ACCEPTANCE.md)
- [Release installation guide](tools/release/README_INSTALL.md)

<p align="center">
  <strong>BUILD THE KEEP. HOLD THE LINE.</strong><br>
  <sub>Stronghold HD — community porting project for Xbox 360 Freeboot.</sub>
</p>
