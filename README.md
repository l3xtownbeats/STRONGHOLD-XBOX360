# STRONGHOLD-XBOX360

Native Xbox 360 Freeboot/RGH/JTAG port of Stronghold (2001), built with CMake, Ninja and the pinned XSDK toolchain.

## Current build state

- XEX2 probe build: CI PASS; this is a diagnostic/native port scaffold, not a complete playable game.
- Current deployment target: `Hdd1:\\Games\\Stronghold360\\`.
- `default.xex` is intentionally a byte-for-byte copy of `StrongholdXbox360.xex` for DashLaunch's Default entry point. This is a packaging alias, not a second executable or an independent build.
- The XEX has not been confirmed on a physical Freeboot console. Xenia runtime is also unconfirmed.

## Build

Requires the pinned XSDK checkout at `$HOME/xsdk` and `$XSDK_PREFIX`:

```sh
cmake -S xbox360 -B build-xbox360 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk-c-only.cmake" \
  -DXSDK_TOOLCHAIN="$XSDK_PREFIX" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-xbox360 --parallel "$(nproc)"
```

Compiler: `powerpc-xsdk-elf-gcc`. Do not substitute Makefile or `xenon-elf-gcc` for this build path.

## Deployment layout

```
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
    binks\\
```

Supply legally owned game data files yourself. Proprietary game assets are not included in this repository. GOD packaging is not required for this unsigned homebrew XEX deployment.

## Audit status

See [PORTING_STATUS_XBOX360.md](PORTING_STATUS_XBOX360.md) for CI run IDs, format audits, open gates and explicit hardware-test status. See [EXTERNAL_REFERENCE_AUDIT.md](EXTERNAL_REFERENCE_AUDIT.md) for upstream format references and licensing/provenance notes.

A green host test, MAP audit or XEX2 build does not establish console runtime stability. A release is not considered complete until the real-console first-boot checks, fuzzing and eight-hour soak have passed.
