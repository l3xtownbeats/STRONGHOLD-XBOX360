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

Copy original game data from a legally owned installation into the deployment layout. No original game assets or installer archives are stored in the public repository or release archive. Real-asset bake/G3/GATE-B checks use a separate private, commit-pinned source and SHA-256 manifest; host CI uses deterministic synthetic fixtures only. F-1 XEX2 is the current delivery format. GOD (F-2) remains unavailable until a real sample is verified and mounted on-console.

## NAND / flash safety

The port does not access NAND: neither reading nor writing. порт не обращается к NAND: ни чтение, ни запись. No XeKeys, flash-device path, KV dependency, or system-firmware dependency is part of the runtime contract. Persistent application data is restricted to `device:/storage`, USB, or HDD; `game:/` is read-only.

## Audit status

See [PORTING_STATUS_XBOX360.md](PORTING_STATUS_XBOX360.md) for CI run IDs, format audits, open gates and explicit hardware-test status. See [EXTERNAL_REFERENCE_AUDIT.md](EXTERNAL_REFERENCE_AUDIT.md) for upstream format references and licensing/provenance notes.

A green host test, MAP audit or XEX2 build does not establish console runtime stability. A release is not considered complete until the real-console first-boot checks, fuzzing and eight-hour soak have passed.

## Release downloads

Official downloads are published only as assets on the repository's [GitHub Releases page](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases). CI artifacts are staging/evidence, not official download links. Do not use third-party mirrors.

The F-1 release archive contains only project XEX2 files and documentation. No original game assets or Aurora plugin are included. See [the release installation guide](tools/release/README_INSTALL.md), [first-boot acceptance checklist](FIRST_BOOT_ACCEPTANCE.md), and [M-GOD status](M-GOD_MILESTONE.md).

A release asset must not be described as available until it exists on the GitHub Releases page. The current build is still a diagnostic/incremental port scaffold, not a complete playable game.
