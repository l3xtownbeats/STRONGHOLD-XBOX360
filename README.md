# StrongholdHD — Xbox 360 Native Port

Native Xbox 360 Freeboot/RGH/JTAG port of Stronghold (2001), built with CMake, Ninja and the pinned XSDK toolchain.

## Current build state — verified 2026-12-06

- **Primary XEX2 build: PASS.** `StrongholdHD.xex` is 811,008 bytes; SHA-256 `30450351316650e75238c87cfb9a066e9bed0a29671fa5908fe3cf7f069285cf`. XEX2 inspection and retail-import policy pass (Title ID `0x53545250`, 2 import libraries, 3 sections, 84 imports). It is unsigned for the RGH/Freeboot target.
- **FreeBoot distribution package: PASS.** \`StrongholdHD-XEX2-FreeBoot.zip\` is 352,377 bytes; SHA-256 \`62468085df587bbde0a4e2f8a756ea3b7475953b2341490293519b823a6eb12d\`. ZIP CRC, internal file inventory, XEX byte identity and SHA-256 manifest checks pass.
- **Exact-artifact Xenia Canary smoke: PASS.** The same `StrongholdHD.xex` hash remained active in Xenia for 15 seconds; the host log had no crash/exception marker. This is an emulator process-survival smoke, not proof of correct graphics or gameplay. The log still contains unknown Xenos register writes and an unresolved `SetUnhandledExceptionFilter` extern warning.
- Host regression tests, GCC static analysis, R101 NAND/flash source gate, public source-archive lock, XEX2 build, release staging and release-lock ledger all pass on the verified Fast Track run. The diagnostic pre-N package was published; the v1.0 release job correctly remains skipped.
- **This is not yet a playable Stronghold port.** `xbox360/main.c` still starts the native asset probe / first SHBE-MAP renderer. The PE32 loader and HLE components exist, but the original PC `Stronghold.exe` entrypoint and game loop are not yet wired into the production XEX. No campaign, construction, combat, AI, save/load or complete controller adapter has been proven in-game.
- **Localization and controls:** Russian V3 text/SHBE atlas assets and portable gamepad-control tests are validated; complete in-game Russian coverage and actual engine callback integration remain unverified.
- **Performance/display:** 1080p output and sustained 60 FPS have not been measured. Xenia's 15-second smoke is not a frame-rate benchmark; physical Xenos/Freeboot timing and long-session stability remain open.
- **Hardware:** no physical Xbox 360 RGH/JTAG boot, Aurora launch, USB/HDD relocation test, XBDM/PIX session or controller playtest has been recorded.

Current deployment target: `Hdd1:\\Games\\StrongholdHD\\`. The only primary launch filename is `StrongholdHD.xex`; this verified XEX is an incremental diagnostic build, not the final game release.
## Verified source corpus

The user's Library contains the single-file Stronghold HD, Stronghold 2001 and Stronghold DE archives. The public GitHub `ARHIVE/` folder retains the 23-volume HD archive and 21-volume HD VIDEO archive as owner-authorized source inputs. Their identities, inventories, cross-edition comparisons, Russian V3 text overlays and SHBE atlas are recorded in [the source resource matrix](docs/SOURCE_RESOURCE_MATRIX.md).

HD is the primary game/data edition. The full 63-map Stronghold 2001 corpus is already represented in HD by byte-identical map content; 2001 remains useful for its 53 WAV files and original-edition comparisons. DE supplies 78 unique additional map contents plus high-resolution PNG/help resources; these remain optional until runtime metadata and references are validated.

## Source archive integrity and release exclusion

The 44 owner-authorized RAR volumes in `ARHIVE/` (23 HD + 21 HD VIDEO) are pinned in `ARHIVE_LOCK.json` by Git blob SHA-1, file mode and byte size. CI verifies the exact tree metadata without downloading or unpacking the large RAR payloads. Release packagers stage only `StrongholdHD.xex` and explicitly selected runtime data/documentation; source RAR volumes are never copied into JTAG/GOD packages. The archives remain in `ARHIVE/` per the owner's instruction; none are moved to private storage or deleted.

The separate `SOURCE ARCHIVE LOCK` job verifies the exact source-volume inventory and release exclusion. A GitHub ruleset with required status checks and Code Owner review is still needed for hard branch protection.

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

The F-1 release archive contains only project XEX2 files and documentation. No original game assets or Aurora plugin are included. See [the release installation guide](tools/release/README_INSTALL.md), [first-boot acceptance checklist](FIRST_BOOT_ACCEPTANCE.md), and [M-GOD status](M-GOD_MILESTONE.md).

A release asset must not be described as available until it exists on the GitHub Releases page. The current build is still a diagnostic/incremental port scaffold, not a complete playable game.
