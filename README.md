# STRONGHOLD-XBOX360

Native Xbox 360 Freeboot/RGH/JTAG port of Stronghold (2001), built with CMake, Ninja and the pinned XSDK toolchain.

## Performance and stability targets

The mandatory acceptance matrix is [docs/PERFORMANCE_ACCEPTANCE_XBOX360.md](docs/PERFORMANCE_ACCEPTANCE_XBOX360.md): 1280×720 internal rendering, 60 FPS target, frame-time percentiles, large-battle load, Xenon/VMX128 CPU use, Xenos/eDRAM, memory/streaming budgets, save recovery, audio and physical-console soak. These are targets; current XEX/Xenia diagnostics do not count as physical Xbox 360 acceptance.

## Final product objective

The required final product is the **complete native Stronghold (2001) PC-to-Xbox 360 port**, not a one-mission demo: a project-owned PowerPC/Xenon `default.xex`, the complete original game, every original campaign/mission/game mode, full Russian localization, complete Xbox 360 controller support, save/load, stable physical Freeboot/RGH/JTAG operation, a verified GOD package, a separate JTAG/RGH XEX package, SHA-256 manifests and technical documentation. Apply quality improvements with verified HD-or-better assets where provenance, format, rendering and console memory/performance budgets permit; preserve original game content and mechanics. See [docs/FULL_PRODUCT_SCOPE.md](docs/FULL_PRODUCT_SCOPE.md) for the complete deliverables and acceptance checklist.

## First playable milestone (engineering gate only)

The one-mission economy/build/combat/waves/victory loop described in [docs/V1_PLAYABLE_SCOPE.md](docs/V1_PLAYABLE_SCOPE.md) is an intermediate vertical slice used to prove the engine and simulation architecture. It does **not** reduce or replace the final product scope above. Save/load, remaining campaigns/missions/modes, complete Russian UI/localization, final asset-quality activation and packaging may be staged after the first loop, but they remain mandatory final deliverables. A compiled XEX, map preview, renderer demo, host test or Xenia-only execution is never final acceptance.

## Current build state

- **Current code state:** native XEX2 diagnostic/renderer scaffold, not a complete playable Stronghold port. The portable mission lifecycle module is present but is not an integrated campaign/gameplay loop. Campaign systems, full UI/gameplay binding, complete asset resolver, all mission modes, persistence, audio and final Russian UI are not accepted.
- **Fast Track / Xenia:** run [47393994867](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47393994867) passed on branch commit `d5aaf11aaa7f272212f4417efbb4f95547b66fc4`. The Xenia Canary profile is explicitly `original_map_preview`, not gameplay: 43 windows, minimum 59.952 FPS, maximum frame 17.732 ms, zero frames >50 ms, title heap peak 1 MiB, physical-memory growth 0, Xenos texture peak 256 KiB. It rendered the CRC-valid original `mission0.map` mesh at 1280×720 offscreen; display output is none. This is emulator diagnostic evidence, not a physical-console benchmark.
- **Runtime asset status in that Xenia run:** `stronghold.mlb` was accepted as 359 physically bounded records (header word 1000, four zero-padding bytes); 176 mission-description strings contained Cyrillic. The staged `sh.tex` was 201,000 bytes and the runtime probe reported FAIL with zero indexed sections/strings; Russian UI status was NO. The verified private original Russian `sh.tex` is a distinct 205,026-byte source and is not the same CI-staged file. Do not claim complete Russian UI localization from the mission-text result.
- Xenia MAP directory enumeration still returned zero matches; the test succeeded through the logged direct-path fallback to `game:/data/maps/mission0.map`.
- In run #473939, G3 Reference and GATE-B were skipped because the private source/manifest is not mounted in CI. The v1.0 publisher was skipped by the release lock.
- Current deployment target: `Hdd1:\\Games\\Stronghold360\\`.
- The current diagnostic `default.xex` is copied byte-for-byte from `StrongholdXbox360.xex`; this is a packaging alias for the probe build, not proof that the final project-owned game executable exists.
- **Physical Xbox 360:** not tested. No full mission, campaign, save/load, GOD mount/launch or hardware performance acceptance is claimed. PR #27 remains unmerged; `main` is not changed by this development branch.

## Private asset intake snapshot

The user-provided `Stronghold - MAP + GM1 HD.rar` source and its private extracted ZIP were verified locally on 2026-12-04: archive SHA-256 `c9841a39bbaf3f214d8a0cb1aa157b9a6f48247c29b3d47a6904c2e869d9a047`; private ZIP SHA-256 `06caab59997e5a06a8ca05428a2377413908b307bbc4beb1d906ce38b7a015b7`; private manifest SHA-256 `a24db92eb0057e0a544305c484087b3ff07c68022c6da40f0a2754bd0f1bcb80` (837/837 PASS). The archive contains 115 MAP, 180 GM1 and 532 TGX files; it is a supplemental asset pack, not a complete base installation. It does not contain `stronghold.mlb`, `sh.tex`, `fx`, `help` or `binks`. Those base resources are present in the immutable original installer archive under `ARHIVE/` at commit `71d3638a3cb9a9bb6657364efa9e4a65cb194aa9`; its historical InstallShield inventory records `stronghold.mlb` (56,454 bytes), `sh.tex` (201,000 bytes), 63 original MAPs, 180 GM1, 482 GFX, 29 GFX8, 1,975 FX and 95 BINK files. `tile_land8.gm1` matches the historical original InstallShield SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`. Keep source assets private; the supplemental pack includes mixed-provenance maps. The older 512x576 atlas was rejected because it clipped 180 pixels; a corrected private 512x577 SHBE (SHA-256 `ba793bebac36dc25fb0caa24b0fe93963ec62e40cfef85c739c4e903aeea5d24`) has 512/512 groups and zero pixel mismatches, named exactly `tile_land8-atlas.shbe` for runtime path `game:/data/bake/tile_land8-atlas.shbe`. The Xenia integration branch now extracts only base metadata/directories and `mission0.map` into the ephemeral runner, without uploading source assets; the strict real-map CI result is pending. Gameplay tile-to-atlas semantics/render integration and physical console acceptance remain open.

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
