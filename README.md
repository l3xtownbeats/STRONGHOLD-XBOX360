# STRONGHOLD-XBOX360

Native Xbox 360 Freeboot/RGH/JTAG port of Stronghold (2001), built with CMake, Ninja and the pinned XSDK toolchain.

## Current build state — mission 1 preview test

- The current `StrongholdHD.xex` normal boot path selects the exact original `game:/data/maps/mission1.map` file; it no longer enumerates the maps directory or silently chooses an arbitrary map.
- Selection is grounded in the original PE32 map-index table at VA `0x0061BC70`: entry 1 resolves to `mission1.map`. The original resolver/caller sequence defaults a non-positive map index to 1.
- When the original user-owned HD data is installed, the XEX decodes the MAP container and presents its embedded 200×200 map preview as an isometric diamond mesh. The overlay also attempts to show Military Campaign mission 1 briefing text from `sh.tex`.
- **This is a map-and-briefing preview test, not a playable mission.** The original PC `Stronghold.exe` entrypoint/game loop, terrain-to-GM1 semantic renderer, campaign triggers, units, economy, AI, combat and save/load are not connected to the production XEX.
- The package is binary-only; original game data are not bundled. Copy data from a legally owned installation as described below. No physical Xbox 360 boot is claimed.

## Current build state

- XEX2 probe build: CI PASS on pinned XSDK; this remains a diagnostic/native port scaffold, not a complete playable game.
- Xenia Canary offscreen Xenos diagnostic: PASS on build `39101325e42774037ec326ab7fb9530d8ad72b63`; the current CI run used the explicitly labelled generated checkerboard because no original MAP tree was mounted. These metrics are not gameplay, map, or physical-console acceptance.
- The Xenia profile now attempts a CRC-valid original MAP preview first and reports full profile PASS only after its diamond mesh is submitted; the checkerboard fallback is reported as DIAGNOSTIC_PASS.
- Current deployment target: `Hdd1:\\Games\\Stronghold360\\`.
- The JTAG/RGH build has one primary CMake/XEX2 target named `StrongholdHD`; it directly emits `StrongholdHD.xex`, which is launched from Aurora/DashLaunch. No post-build copy/alias is used to manufacture the launch image.
- The XEX has not been confirmed on a physical Freeboot console. R93 is partially advanced: a user-provided private HD MAP+GM1 bundle is SHA-256 verified (837/837 files), but is not mounted into CI; MAP provenance is mixed and original audio/video/executable assets remain unavailable.

## Private asset intake snapshot

The user-provided `Stronghold - MAP + GM1 HD.rar` source and its private extracted ZIP were verified locally on 2026-12-04: archive SHA-256 `c9841a39bbaf3f214d8a0cb1aa157b9a6f48247c29b3d47a6904c2e869d9a047`; private ZIP SHA-256 `06caab59997e5a06a8ca05428a2377413908b307bbc4beb1d906ce38b7a015b7`; private manifest SHA-256 `a24db92eb0057e0a544305c484087b3ff07c68022c6da40f0a2754bd0f1bcb80` (837/837 PASS). The archive contains 115 MAP, 180 GM1 and 532 TGX files. `tile_land8.gm1` matches the historical original InstallShield SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`. Keep all source assets private; the archive includes mixed-provenance maps and is not a full original installation. The older 512x576 atlas was rejected because it clipped 180 pixels; a corrected private 512x577 SHBE (SHA-256 `ba793bebac36dc25fb0caa24b0fe93963ec62e40cfef85c739c4e903aeea5d24`) has 512/512 groups and zero pixel mismatches, named exactly `tile_land8-atlas.shbe` for runtime path `game:/data/bake/tile_land8-atlas.shbe`. A host verifier is being added to CI; gameplay tile-to-atlas semantics/render integration remain open. GitHub Actions still has no private source mount, so R93/GATE-B remain open.

## Immutable archive protection

The public `ARHIVE/` directory is metadata-only: only `ARHIVE/README.md` is allowed. `ARHIVE_LOCK.json` records the historical archive inventory and the pending private-source state; it does not claim that archive payloads are stored or hash-pinned in the public tree. The `Public source metadata lock` workflow checks the complete directory tree and rejects proprietary payload files. Original source archives belong in a private, immutable, commit-pinned source with `SHA256SUMS.txt`; that source is not yet configured (`awaiting_private_source`). Changes to `ARHIVE/`, the lock or the guard require repository-owner review through `.github/CODEOWNERS`. Removing files from the current branch does not rewrite earlier Git commits; historical Git objects remain unless history is separately rewritten.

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

## Native gamepad control

The current C17 deterministic controller slice is documented in
[xbox360/GAMEPAD_CONTROL_V6.md](xbox360/GAMEPAD_CONTROL_V6.md). See the [controller development journal](xbox360/GAMEPAD_CONTROL_JOURNAL.md) for implementation and CI evidence. It corrects
left-stick camera/right-stick focus ownership, adds radial deadzones and a
two-frame input edge buffer, and routes BUILD/SQUAD/TEMPLATE/MENU contexts. It also uses per-stick movement thresholds for double-B cancel, suppresses LT gestures across menu transitions, and exposes persistent ATTACK/PATROL/HOLD stance in SQUAD.
A separate pinned XSDK + SDL-xenon run (47446216313) has now built and XEX2-inspected `StrongholdK4.xex` (2,322,432 bytes, Title ID 0x53545250, 2 libraries, 3 sections); the artifact is diagnostic-only and predates the latest hardening. An integer inverse MAP projection now round-trips the complete 80,400-cell diamond, but the live world-unit scale still requires camera calibration. It also rejects aliased outputs and tests deterministic half-cell tie-breaking. The K4 Xenos diagnostic also consumes these inputs and shows a neutral focus marker, Q16 zoom and action/state logs; it explicitly reports that the world validator and RTS unit host are not attached. Host syntax tests use test-only SDL3/XSDK declarations. Fast Track also has an isolated `k4-diagnostic` lane that builds only `StrongholdK4.xex` with pinned XSDK/SDL-xenon, checks the XEX2 imports, and uploads a diagnostic artifact without publishing a release or checking out source archives. Host tests are included in Fast Track. This is controller-core integration,
not a claim that the diagnostic asset renderer is already a playable RTS.

## Deployment layout

```
Hdd1:\\Games\\Stronghold360\\
  StrongholdHD.xex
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

Copy MAP files from a legally owned Stronghold installation into `data/maps`. The deployment can combine original Stronghold 1 gameplay/UI assets with higher-resolution Definitive Edition splash, victory and credits artwork. Original frontend controls, fonts, icons and GM1 terrain stay from Stronghold 1; ED campaign/siege maps remain separate optional screens. Use `tools/bake/hybrid_visual_sources.py` with a locally held SHA-256 manifest to select and bake this set. GM1/TGX/BIN-derived images are decoded offline only and shipped to the console as SHBE v1 RGBA8 blocks under `data/bake`; the production XEX does not link GM1/TGX decoders. The public repository contains no source archive volumes; the 63-volume inventory is historical metadata only. Keep the original Stronghold, MAP/GM1/TGX and BINK archives in the private asset source, not in this Git repository or project releases. R93 remains pending until that private repository, immutable commit and `SHA256SUMS.txt` digest are configured and verified. Every production bake input must be present in the private manifest, and both the manifest digest and individual asset digest must be checked before output. CI currently has no verified private-source mount, so archive extraction, full-source auditing and GATE-B remain blocked until that source is connected. F-1 XEX2 is the current delivery format. GOD (F-2) remains unavailable until a real sample is verified and mounted on-console.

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
