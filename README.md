# STRONGHOLD-XBOX360

Native Xbox 360 Freeboot/RGH/JTAG port of Stronghold (2001), built with CMake, Ninja and the pinned XSDK toolchain.

## Current build state

- XEX2 probe build: CI PASS on pinned XSDK; this remains a diagnostic/native port scaffold, not a complete playable game.
- Latest successful CI: run [47443621785](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47443621785), PR head `8be977a00e974f6c9a76242460b4849a41bc3543` (CI merge commit `3117597c4c7ba4dcb5234f7cd1bd2cd08c962ed0`). GATE-A host tests, static analysis, pinned XSDK/XEX2 build, release staging and the separate Xenia diagnostic-profile job passed; private MAP/GM1 gates were skipped because the CI private-source mount is not configured. The dedicated `StrongholdXeniaProfile.xex` ran 41 offscreen windows at a minimum 59.953 FPS with zero >50 ms freezes and stable memory. The guest log explicitly reports `data=missing`, Russian bindings `0/8`, `0/7`, `0/21`, `0/5`, and `GENERATED_DIAGNOSTIC_ONLY` checkerboard fallback. This is a renderer/frame-loop diagnostic only; it does not run the release `default.xex`, original map, campaign or gameplay.
- The Xenia profile now attempts a CRC-valid original MAP preview first and reports full profile PASS only after its diamond mesh is submitted; the checkerboard fallback is reported as DIAGNOSTIC_PASS.
- Current deployment target: `Hdd1:\\Games\\Stronghold360\\`.
- `default.xex` is intentionally a byte-for-byte copy of `StrongholdXbox360.xex` for DashLaunch's Default entry point. This is a packaging alias, not a second executable or an independent build.
- The XEX has not been confirmed on a physical Freeboot console. R93 is partially advanced: a user-provided private HD MAP+GM1 bundle is SHA-256 verified (837/837 files), but is not mounted into CI; MAP provenance is mixed and original audio/video/executable assets remain unavailable.

## REV.93 — gamepad-to-RTS selection bridge

- Added `xbox360/rts_input_router.c/.h` to coordinate normalized XInput edges, timed pad commands, unit type selection and the four control groups.
- Host tests cover double-tap same-type selection, D-pad hold-to-assign, D-pad tap-to-select, and fail-closed missing-focus/group-storage cases. Fast Track run `47441877704` passed the GATE-A host/static-analysis/XEX2 job.
- The router is an integration seam only: it is not yet wired to a live Stronghold world state or the diagnostic `main.c` loop. See [`docs/RTS_INPUT_ROUTER.md`](docs/RTS_INPUT_ROUTER.md).
- Engine reuse limits and pinned reference decisions are recorded in [`docs/ENGINE_SOURCE_REUSE_AUDIT.md`](docs/ENGINE_SOURCE_REUSE_AUDIT.md).

## REV.94 — bounded world runtime composition

- Added `xbox360/world_runtime.c/.h` as a caller-owned, allocation-free world-state composition layer for live unit records, selection, four control groups and the REV.93 controller router.
- The router now has a tested adapter that consumes the same world-owned roster: focus validation, rectangle selection, double-tap type selection, group assignment/selection, unit removal cleanup and capacity/duplicate guards.
- Added `xbox360/tests/test_world_runtime.c`; Fast Track runs it with GCC `-fanalyzer` in both the fast regression and static-analysis passes. The native CMake/XEX2 target compiles the new module.
- This is not yet wired into `main.c` or a verified MAP-to-world adapter. Buildings, terrain semantics, simulation ticks, command execution, campaigns and save/load remain unimplemented. See [the bounded world runtime contract](docs/WORLD_RUNTIME_V1.md).

## Private asset intake snapshot

The user-provided `Stronghold - MAP + GM1 HD.rar` source and its private extracted ZIP were verified locally on 2026-12-04: archive SHA-256 `c9841a39bbaf3f214d8a0cb1aa157b9a6f48247c29b3d47a6904c2e869d9a047`; private ZIP SHA-256 `06caab59997e5a06a8ca05428a2377413908b307bbc4beb1d906ce38b7a015b7`; private manifest SHA-256 `a24db92eb0057e0a544305c484087b3ff07c68022c6da40f0a2754bd0f1bcb80` (837/837 PASS). The archive contains 115 MAP, 180 GM1 and 532 TGX files. `tile_land8.gm1` matches the historical original InstallShield SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`. Keep all source assets private; the archive includes mixed-provenance maps and is not a full original installation. The older 512x576 atlas was rejected because it clipped 180 pixels; a corrected private 512x577 SHBE (SHA-256 `ba793bebac36dc25fb0caa24b0fe93963ec62e40cfef85c739c4e903aeea5d24`) has 512/512 groups and zero pixel mismatches, named exactly `tile_land8-atlas.shbe` for runtime path `game:/data/bake/tile_land8-atlas.shbe`. A host verifier is being added to CI; gameplay tile-to-atlas semantics/render integration remain open. GitHub Actions still has no private source mount, so R93/GATE-B remain open.

## Immutable archive protection

All 63 RAR source volumes and the archive index under `ARHIVE/` are pinned in `ARHIVE_LOCK.json` by Git blob SHA-1, file mode and byte size. The `ARHIVE immutable source lock` workflow checks the complete Git tree without downloading the 1.57 GiB archive blobs. It fails on any deletion, rename, replacement, added file or modified byte. Changes to `ARHIVE/`, the lock or the guard require repository-owner review through `.github/CODEOWNERS`.

**Hard merge blocking** requires a GitHub ruleset on `main` with required status check `ARHIVE immutable source lock` and required Code Owner review. No repository ruleset is currently configured, and the connected GitHub integration cannot administer branch-protection settings; until that rule is enabled in repository settings, the CI guard detects and fails unsafe changes but cannot prevent a repository administrator from bypassing it.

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
    maps\\
    bake\\
      sh1-background-720p.shbe  (optional, original 1920x1200 SH1_Back; preferred)
      logo1.shbe
      startup-screen.shbe
      startup-screen-hd.shbe  (optional, verified HD splash)
      frontend-main.shbe
      frontend-background-720p.shbe  (optional, preferred when present)
      interface-atlas.shbe
      tile_land8-atlas.shbe
```

Display profile: the pinned XSDK presents a 1280x720 Xenos frame and scales it through the hardware display scaler to the dashboard's configured output, including progressive 1920x1080 when the console is configured for 1080p. The XEX logs both render and output dimensions; interlaced 1080i is labelled separately. This is a 720p internal render with 1080p output scaling, not a claimed native 1920x1080 framebuffer or a completed hardware acceptance test. Full-screen source artwork is Lanczos-downscaled offline for the 720p frame and receives hardware bilinear filtering; gameplay tiles, atlases, glyphs and controls remain point-sampled.

Copy MAP files from a legally owned Stronghold installation into `data/maps`. The deployment can combine original Stronghold 1 gameplay/UI assets with higher-resolution Definitive Edition splash, victory and credits artwork. Original frontend controls, fonts, icons and GM1 terrain stay from Stronghold 1; ED campaign/siege maps remain separate optional screens. Use `tools/bake/hybrid_visual_sources.py` with a locally held SHA-256 manifest to select and bake this set. GM1/TGX/BIN-derived images are decoded offline only and shipped to the console as SHBE v1 RGBA8 blocks under `data/bake`; the production XEX does not link GM1/TGX decoders. The repository stores all 63 source-input RAR volumes in the separate top-level `ARHIVE/` folder: `ARHIVE/Stronghold.part01–28.rar`, `ARHIVE/binks.part1–3.rar`, and `ARHIVE/MAP + GM1 + TGX ED.part01–32.rar`. These are audit inputs, not release payloads: extracted proprietary game assets must not be copied into project releases or redistributed. The source-archive audit verifies volume numbering and SHA-256 for all three sets, tests and extracts the Stronghold and MAP/GM1/TGX archives into isolated CI directories, inventories and hashes their resource files, and probes all extracted MAP files with the production C parser. BINK receives a separate integrity and aggregate `.bik` inventory check without extraction or exposure of internal member names. Public archive presence alone does not satisfy R93 provenance: R93 remains pending until the original private asset repository, immutable commit and manifest digest are verified. Every production bake input must be present in that private source's `SHA256SUMS.txt`, and both the manifest digest and individual asset digest are checked before output. F-1 XEX2 is the current delivery format. GOD (F-2) remains unavailable until a real sample is verified and mounted on-console.

## Native Russian source text

The selected Stronghold HD `sh.tex` and HD-layout `stronghold.mlb` now have bounded native
PowerPC readers, indexed lookup and UTF-8 conversion. The HD `sh.tex` uses
CP1251 text widened into 16-bit little-endian words; the reader detects this
format and also supports native UTF-16LE. The XEX diagnostic overlay shows
Russian UI/mission text previews and reports Cyrillic independently. This is
the first runtime localization slice, not a claim of full
menu/HUD/help/campaign translation. See
[the Russian runtime and source audit](docs/NATIVE_RUSSIAN_TEXT_RUNTIME.md).

## Package a verified GM1 atlas for the console

After baking the private atlas to SHBE v1, package it without copying proprietary
source assets into the repository:

```sh
python3 tools/bake/package_gm1_runtime.py \
  deployment/data/bake/tile_land8-atlas.shbe \
  --output-dir deployment/gm1-runtime
```

The command validates SHBE magic/version/type, dimensions, exact RGBA payload
length, pixel count, CRC32 and the 8 MiB runtime read cap. It emits
`deployment/gm1-runtime.zip` with the exact deployment path
`data/bake/tile_land8-atlas.shbe`, a JSON manifest, SHA256SUMS and Russian
installation instructions. Extract the ZIP into
`Hdd1:\\Games\\Stronghold360\\`; press **Y** in the port to open the
GM1 atlas. This packages the atlas only: it does not assert MAP tile-ID
semantics, campaign rendering, or gameplay integration.

## Offline GM1/TGX bake

The host exporter is pinned to the MIT reference
`PodeCaradox/Gm1KonverterCrossPlatform` commit
`8402c8ddd232739052ef1de059a031a7b59fdc90`. It only processes an original,
legally acquired asset already present in the private source and its SHA-256 manifest.

GM1:

```sh
dotnet run --configuration Release -p:NuGetAudit=false \
  --project tools/gm1-reference/Gm1ReferenceExport.csproj \
  -p:ReferenceCorePath=/path/to/Gm1KonverterCrossPlatform.Core -- \
  "$PRIVATE_ASSET_ROOT/data/gm/tile_land8.gm1" build/gm1-reference

python3 tools/bake/gm1_tgx_reference_to_shbe.py \
  --kind gm1 --source-root "$PRIVATE_ASSET_ROOT" \
  --manifest "$PRIVATE_ASSET_ROOT/SHA256SUMS.txt" \
  --manifest-sha256 "$EXPECTED_MANIFEST_SHA256" \
  --source-asset data/gm/tile_land8.gm1 \
  --reference-output build/gm1-reference \
  --output-dir deployment/data/bake
```

TGX uses the same exporter with `-- --tgx INPUT.tgx OUTPUT_DIR` and the converter
with `--kind tgx --source-asset data/gfx/logo1.tgx --reference-output OUTPUT_DIR
--output-dir deployment/data/bake --output-name logo1.shbe`. The converter verifies
the private manifest, original asset hash, reference revision, rendered group hashes
and each SHBE output. No installer extraction is performed by the bake tool.

## NAND / flash safety

The port does not access NAND: neither reading nor writing. порт не обращается к NAND: ни чтение, ни запись. No XeKeys, flash-device path, KV dependency, or system-firmware dependency is part of the runtime contract. Persistent application data is restricted to `device:/storage`, USB, or HDD; `game:/` is read-only.

## Audit status

See [PORTING_STATUS_XBOX360.md](PORTING_STATUS_XBOX360.md) for CI run IDs, format audits, open gates and explicit hardware-test status. See [EXTERNAL_REFERENCE_AUDIT.md](EXTERNAL_REFERENCE_AUDIT.md) for upstream format references and licensing/provenance notes.

A green host test, MAP audit or XEX2 build does not establish console runtime stability. A release is not considered complete until the real-console first-boot checks, fuzzing and eight-hour soak have passed.

## Release downloads

Official downloads are published only as assets on the repository's [GitHub Releases page](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases). CI artifacts are staging/evidence, not official download links. Do not use third-party mirrors.

The F-1 release archive contains only project XEX2 files and documentation. No original game assets or Aurora plugin are included. See [the release installation guide](tools/release/README_INSTALL.md), [first-boot acceptance checklist](FIRST_BOOT_ACCEPTANCE.md), and [M-GOD status](M-GOD_MILESTONE.md).

A release asset must not be described as available until it exists on the GitHub Releases page. The current build is still a diagnostic/incremental port scaffold, not a complete playable game.
