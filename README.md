# StrongholdHD — Xbox 360 Native Port

Native Xbox 360 Freeboot/RGH/JTAG port of Stronghold (2001), built with CMake, Ninja and the pinned XSDK toolchain.

## Current status — verified 2026-12-06

### Standard Xbox 360 XEX2 build

- Fast Track run **4998** (`47659687669`), source commit `f76287d51ba0bc076c2301c26a6533c9a39c4831`: host tests PASS, GCC static analysis PASS, R101 PASS, source archive lock PASS and XSDK XEX2 build PASS.
- `StrongholdHD.xex`: **851,968 bytes**, SHA-256 `7931fceb342cee7d792e1c3e6b0600759d8181d9bba2fcccd70029784145992c`. XEX2 retail inspection: Title ID `0x53545250`, two import libraries, three sections.
- Host regression includes a 1,559-target stress test for sorted guest-VA dispatch across game-code and import-stub ranges.
- This standard XEX remains the native asset-probe / SHBE-MAP renderer. It is not a playable PC-game port. Xenia/runtime/physical-console validation for this exact build was skipped.

### Experimental original-PC execution path

- Full direct-call closure workflow run **94** (`47658371053`) passed using the exact owner-supplied PE32 `Stronghold.exe` (2,787,616 bytes; SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`).
- Closure: **1,559** reachable function entries, 5,170 direct-call references, 1,446 unique direct targets and **627 indirect-call sites**. All 1,559 lifted functions were zero-TODO; 0 TODO and 0 translation exceptions. The 109-target EH3 static metadata gate passed.
- Xenon PPC compile and isolated XEX2 link passed. Experimental full-closure XEX: **8,404,992 bytes**, SHA-256 `6fb275d2f5541e0ea46ef0eca7f3e2efe69f0cf149bef7714ad2c0d80f1f706d`.
- This is compile/link evidence, not proof of guest runtime success. The report is explicitly marked `LIFT_COVERAGE_ONLY_NOT_DIFFERENTIAL_NOT_PRODUCTION_LINKED`. The PE's indirect-call targets, full Win32/DirectDraw behavior, audio/video, Xenos presentation, campaign logic and physical-console behavior remain unverified.
- A follow-up full-closure rebuild is running with fail-closed boot policy and sorted dispatch; it must pass its own gates before superseding the above build evidence.

### Download and release boundary

The repository is public. Binary publication and the JTAG GameData package are guarded for private repositories because their payload includes copyrighted original game data. The closure workflow uploaded metadata-only artifact `15991173365`; the actual XEX payload upload was skipped. The JTAG workflow now consumes only the successful full-closure artifact and retains the private-repository guard. **No new downloadable XEX or JTAG ZIP is currently available.**

### Remaining work before a 100% port

Resolve indirect calls, IAT function pointers, vtables and callbacks; validate imported API semantics; connect guest DirectDraw surfaces and Windows message/input handling to Xenos and XAM; integrate and verify campaign state, construction, economy, units, pathfinding, combat, AI, save/load, music, speech and complete UI. Then run the full game under Xenia with visual evidence and test on a physical Freeboot/RGH/JTAG console. A 100% playable release has not been achieved.

Localization: Russian V3 text and asset audits exist, but complete in-game Russian coverage remains unverified.

## Verified source corpus

The user's Library contains private source archives for Stronghold HD, Stronghold 2001 and Stronghold DE. The public Git tree is code/tooling/documentation only: original game archives and extracted proprietary payloads are not included in the current tree. The verified HD MAP+GM1 snapshot is recorded in `SOURCE_LOCK.json`, but it is not yet pinned to a private Git repository and is not mounted into GitHub Actions. Consequently real-asset CI gates remain skipped.

HD is the primary game/data edition. Stronghold 2001 and DE are comparative/secondary sources; their files must be provenance-checked and hash-verified before runtime integration. The 115-map HD MAP+GM1 snapshot is mixed-provenance and must not be treated wholesale as the official Stronghold (2001) campaign.

## Source archive integrity and release exclusion

The public source-policy job checks that no game-payload extensions are tracked in the current Git tree and that release packagers stage the canonical `StrongholdHD.xex`. The current-tree check does not by itself prove that proprietary blobs have been purged from every historical Git commit. A complete history rewrite/filter-repo operation remains outstanding and requires a controlled force-push. Private asset CI is configured to consume a commit-pinned private repository through `STRONGHOLD_ASSET_READ_TOKEN`, but the private repository, immutable commit and manifest hash are not yet configured.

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
Hdd1:\\Games\\StrongholdHD\\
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

Use HD as the primary game and campaign data corpus. Use the 2001 archive for its 53 WAV files and original-edition comparisons; its 63 unique MAP contents are already represented in HD. Use DE's 78 unique map contents only as optional additional maps after section, object-reference, terrain-ID and metadata validation; DE's 212 PNG and 405 HTML files are supplementary visual/help resources. Use the validated Russian V3 overlays at `data/sh.tex` and `data/stronghold.mlb`, not the English text files in the original HD RAR. The native target now includes MAP/GM1/TGX readers; the corrected 512x577 SHBE atlas remains the validated Xenos tile-atlas path while terrain/object semantics continue to be integrated. Source RAR volumes are excluded from release packages, and extracted proprietary assets are not copied into public source control. F-1 XEX2 is the current delivery format. GOD (F-2) remains unavailable until a real sample is verified and mounted on-console.

## Package a verified GM1 atlas for the console

After baking the verified atlas to SHBE v1, package it without copying proprietary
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
`Hdd1:\\Games\\StrongholdHD\\`; press **Y** in the port to open the
GM1 atlas. This packages the atlas only: it does not assert MAP tile-ID
semantics, campaign rendering, or gameplay integration.

## Offline GM1/TGX bake

The host exporter is pinned to the MIT reference
`PodeCaradox/Gm1KonverterCrossPlatform` commit
`8402c8ddd232739052ef1de059a031a7b59fdc90`. It only processes an original,
legally acquired asset already present in the local source root and its SHA-256 manifest.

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
the source manifest, original asset hash, reference revision, rendered group hashes
and each SHBE output. No installer extraction is performed by the bake tool.

## NAND / flash safety

The port does not access NAND: neither reading nor writing. порт не обращается к NAND: ни чтение, ни запись. No XeKeys, flash-device path, KV dependency, or system-firmware dependency is part of the runtime contract. Persistent application data is restricted to `device:/storage`, USB, or HDD; `game:/` is read-only.

## Audit status

See [PORTING_STATUS_XBOX360.md](PORTING_STATUS_XBOX360.md) for CI run IDs, format audits, open gates and explicit hardware-test status. See [EXTERNAL_REFERENCE_AUDIT.md](EXTERNAL_REFERENCE_AUDIT.md) for upstream format references and licensing/provenance notes.

A green host test, MAP audit or XEX2 build does not establish console runtime stability. A release is not considered complete until the real-console first-boot checks, fuzzing and eight-hour soak have passed.

## Release downloads

Official downloads are published only as assets on the repository's [GitHub Releases page](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases). CI artifacts are staging/evidence, not official download links. Do not use third-party mirrors.

The F-1 release ar## Deployment layout

The standard diagnostic XEX reads resources below `game:/GameData/`. The experimental full-closure build additionally expects the exact original PE32 payload renamed to `GameData/Stronghold.exe.bin`; it is data for the guest loader, not a second Windows executable.

```
Hdd1:\\Games\\StrongholdHD\\
  StrongholdHD.xex
  GameData\\
    Stronghold.exe.bin  (experimental PCRecomp path only)
    stronghold.mlb
    sh.tex
    maps\\
    bake\\
      sh1-background-720p.shbe  (optional)
      de-campaign-map-720p.shbe (optional comparative artwork)
      logo1.shbe
      startup-screen.shbe
      startup-screen-hd.shbe
      frontend-main.shbe
      frontend-background-720p.shbe
      interface-atlas.shbe
      tile_land8-atlas.shbe
```

Display profile: the pinned XSDK presents a 1280x720 Xenos frame and scales it through the hardware display scaler to the dashboard's configured output, including progressive 1920x1080 when the console is configured for 1080p. The XEX logs both render and output dimensions; interlaced 1080i is labelled separately. This is a 720p internal render with 1080p output scaling, not a claimed native 1920x1080 framebuffer or a completed hardware acceptance test. Full-screen source artwork is Lanczos-downscaled offline for the 720p frame and receives hardware bilinear filtering; gameplay tiles, atlases, glyphs and controls remain point-sampled.

Use HD as the primary game and campaign data corpus. Use the 2001 archive for its 53 WAV files and original-edition comparisons; its 63 unique MAP contents are already represented in HD. Use DE's 78 unique map contents only as optional additional maps after section, object-reference, terrain-ID and metadata validation; DE's 212 PNG and 405 HTML files are supplementary visual/help resources. Use the validated Russian V3 overlays at `data/sh.tex` and `data/stronghold.mlb`, not the English text files in the original HD RAR. The native target now includes MAP/GM1/TGX readers; the corrected 512x577 SHBE atlas remains the validated Xenos tile-atlas path while terrain/object semantics continue to be integrated. Source RAR volumes are excluded from release packages, and extracted proprietary assets are not copied into public source control. F-1 XEX2 is the current delivery format. GOD (F-2) remains unavailable until a real sample is verified and mounted on-console.

## Package a verified GM1 atlas for the console

After baking the verified atlas to SHBE v1, package it without copying proprietary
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
`Hdd1:\\Games\\StrongholdHD\\`; press **Y** in the port to open the
GM1 atlas. This packages the atlas only: it does not assert MAP tile-ID
semantics, campaign rendering, or gameplay integration.

## Offline GM1/TGX bake

The host exporter is pinned to the MIT reference
`PodeCaradox/Gm1KonverterCrossPlatform` commit
`8402c8ddd232739052ef1de059a031a7b59fdc90`. It only processes an original,
legally acquired asset already present in the local source root and its SHA-256 manifest.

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
the source manifest, original asset hash, reference revision, rendered group hashes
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
