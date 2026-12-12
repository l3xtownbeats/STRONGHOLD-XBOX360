# Xbox 360 renderer, input and audio audit

Audit date: 2026-12-03
Branch: `main`
Audited source revision: `cbb307198e4c68b0ca1dbc06834aceb010b397b0`

This document describes the code currently present in this repository. It does not claim
that the XEX has been launched on a physical Xbox 360 or run under Xenia Canary.

## Renderer inventory

| Subsystem | Current implementation | Status / boundary |
|---|---|---|
| Display | XSDK 720p presentation, two buffers, swap interval 1 | Implemented in probe |
| GPU | XSDK GPU open/close, target setup, resolve, fence waits | Implemented in probe |
| Shaders | `tgx.vert` and `tgx.frag`, built by `xsdk_add_shaders` | Textured-quad path |
| Texture upload | CPU RGBA to XSDK tiled `R8G8B8A8`, GPU cache invalidation | Implemented |
| TGX | RLE decode, upload and aspect-preserving quad | First image path |
| GM1 UI image | First GM1 image decode and upload | Limited to supported image entries |
| GM1 tile demo | `tile_land8.gm1`, deterministic selection of IDs 0..8, arranged as a synthetic 40x40 grid | Diagnostic demo, not a MAP-driven world |
| MAP preview | MAP preview decompression, palette reconstruction and upload | Preview image only |
| MAP gameplay layers | Seven sections decoded and validated; sample values logged | Not submitted as terrain draw calls |
| Buildings / trees / rocks | IDs are present in MAP layer data | No world-object renderer yet |
| UI / fonts | XSDK text overlay, Cyrillic diagnostic sample | Not the original Stronghold UI |
| Bink video | No playback path in the XEX | Not implemented |

### Important distinction

`load_tile_demo_canvas()` does **not** render section 1001. It builds a synthetic 40x40
grid by selecting GM1 tile IDs 0..8 with a deterministic pseudo-random sequence.
`load_map_preview()` displays the MAP's embedded preview and separately validates
the gameplay layers. There is currently no verified lookup that maps section-1001
values to the corresponding GM1 tile records, so these two paths must not be described
as a real campaign-map renderer.

## Input inventory

Input is polled through `XamInputGetState(0, 0, ...)`.

| Input | Current action |
|---|---|
| Left stick | Pan synthetic tile-demo viewport |
| D-pad | Digital pan |
| LT / RT | Adjust pan speed |
| A | Recenter synthetic tile-demo viewport |
| Y | Toggle synthetic GM1 terrain demo |
| X | Toggle first MAP preview |
| B | Return to startup artwork |
| Back | Exit to dashboard |

The pan path uses an axial dead zone and a shaped response curve. These bindings are
diagnostic controls, not final Stronghold RTS controls (selection, placement, scrolling,
hotkeys, menus or pause).

## Audio inventory

No audio initialization, mixer, voice playback, streaming, music, or SFX calls are
present in `xbox360/main.c` or the current CMake target. Audio is **not implemented**.
The Windows executable's Miles Sound System dependency has not been ported. FMV/Bink
audio is also absent.

### Isolated SDL-xenon qualification path

The optional K5 target (`STRONGHOLD_BUILD_K5_AUDIO=ON`) is a separate audio qualification XEX.
It builds the pinned SDL-xenon SDL 3.4.10 branch as a static library and sends a short stereo
PCM tone through SDL's XSDK audio driver. The probe records `xsdk_audio_stats` (frames played,
silent/late frames and queue timing) to the XSDK title log. Its purpose is to validate the native
Xenon audio feeder and thread placement before any Miles HLE is allowed to enable sound.

K5 is not linked into `StrongholdHD.xex`, does not play Stronghold sounds, and does not replace
the original Miles sample/stream implementation. `AIL_waveOutOpen` remains in explicit
no-audio mode until the original sample, stream refill, handle lifetime and Bink/Miles call paths
are implemented and covered. A K5 XEX2 build is CI evidence only; audible output and long-running
underrun tests still require a physical Freeboot/RGH/JTAG console.

## Build system and exact toolchain

The repository uses CMake + Ninja, not a project Makefile:

- `xbox360/CMakeLists.txt`
- pinned XSDK revision: `7ae10f3d8425e2d5088ecf0523ffcb49f3ec565c`
- compiler: `powerpc-xsdk-elf-gcc`
- ELF-to-XEX: XSDK `tools/elf2xex.py`
- target entry: `StrongholdXbox360.xex`, copied to `default.xex`

The CI build is a C-only XSDK configuration. Do not assume `xenon-elf-gcc` or
`make -j` is the correct command for this checked-in build system.

## Reproducible CI commands

The current workflow performs the equivalent of:

```bash
cmake -S xbox360 -B build-xbox360 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk-c-only.cmake" \
  -DXSDK_TOOLCHAIN="$XSDK_PREFIX" \
  -DCMAKE_BUILD_TYPE=Release

cmake --build build-xbox360 --parallel "$(nproc)" --verbose
```

The CI workflow pins the compiler/toolchain source and caches the compiled cross-toolchain.
For a local build, first install the exact pinned XSDK and its dependencies; the above
commands are not standalone until `$HOME/xsdk` and `$XSDK_PREFIX` exist.

## Deployment layout

For this unsigned development XEX, use an ordinary folder:

```text
Hdd1:\\Games\\Stronghold360\\
  default.xex
  StrongholdXbox360.xex
  data\\
    stronghold.mlb
    sh.tex
    gm\\
    gfx\\
    gfx8\\
    fx\\
    maps\\
    help\\
```

Copy only the user's own original game data into `data`. Launch `default.xex` from
Aurora or XeXMenu. GOD packaging is not used: it adds no performance or compatibility
benefit to this unsigned homebrew development folder and complicates iteration.

## Validation boundary

- Host parser/asset tests: CI green at the audited revision.
- XEX2 build: CI green at the audited revision.
- Static XEX/Xenia scan: performed by the XSDK build tooling; this is not an emulator run.
- Xenia Canary runtime smoke test: not performed / no runtime log available.
- Physical RGH/JTAG console test: not performed / no console log available.
- Campaign, building, units, AI, save/load, music and SFX: not implemented.

Do not mark hardware acceptance complete until a console log and a manual test record exist.


## Full collection cross-check: section 1001 vs GM1

The successful InstallShield inspection run `47071581777` processed all 63 MAP files
with `tile_land8.gm1` decoded to 512 tile entries.

Observed U4 distribution:

| U4 payload size | MAP files |
|---:|---:|
| 0 bytes | 1 |
| 4 bytes | 1 |
| 8 bytes | 6 |
| 12 bytes | 55 |
| **Total** | **63** |

All 63 maps reported `typed layers: 7/7 present`.

The section-1001 range probe is decisive: it is **not** safe to use each 16-bit value
as a direct index into the 512-entry `tile_land8.gm1` tileset.

Across the 63 reports:

- Minimum value observed: 0
- Maximum value observed: 65,535
- Values below 512: 3,287,290
- Values 512 or greater: 1,777,910

This is a distribution/range observation, not a semantic decode. It indicates that
section 1001 contains packed IDs, flags, sentinels, or another encoded field in addition
to any possible direct tile identifiers. The renderer must wait for the correct
translation/lookup logic to be established from the original format implementation
and real asset records. Do not mask values to 9 bits or clamp them into 0..511:
that would silently corrupt the map and conceal the missing decoding rule.

This cross-check did not modify the MAP parser or relax its validation rules.
