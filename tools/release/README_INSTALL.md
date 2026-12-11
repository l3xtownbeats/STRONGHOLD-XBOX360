# Stronghold Xbox 360 — release installation guide

## 1. Release scope and requirements

This package is the native XEX2 delivery format (F-1) for Xbox 360 FreeBoot/RGH/JTAG. It is an unsigned homebrew XEX2; unsigned execution is expected on the stated modified-console target. A retail-signed package is not claimed.

Requirements:
- Xbox 360 with FreeBoot/RGH/JTAG.
- Aurora, XeXMenu, or DashLaunch for the corresponding launch path.
- A legally owned **Stronghold HD 1.11** PC installation and its original installed game data. Do not use the Stronghold 2001 executable or data as a substitute.
- Enough HDD space for the XEX package and the user's own game data directory.

The project TitleID SSOT is `0x53545250`. The built XEX's execution-info TitleID is checked against that one source during CI.

## 2. Installation

### 2.1 FreeBoot / RGH / JTAG — XEX2 folder (available format)

1. Download the ZIP from this repository's GitHub Release page only. Do not use third-party mirrors.
2. Extract `StrongholdHD` into `Hdd1:\\Games\\StrongholdHD\\`.
3. From your own legal **Stronghold HD 1.11** installation, copy the contents of its `App_Executables` directory into `Hdd1:\\Games\\StrongholdHD\\GameData\\`. Rename the copied `Stronghold.exe` to `Stronghold.exe.bin` without modifying its bytes. The original guest bootstrap reads this exact path.
4. The resulting directory must contain:
   - `StrongholdHD.xex`
   - `GameData\\Stronghold.exe.bin` (2,787,616 bytes; SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`)
   - `GameData\\stronghold.mlb`
   - `GameData\\sh.tex`
   - `GameData\\gm\\`, `GameData\\gfx\\`, `GameData\\gfx8\\`, `GameData\\fx\\`, `GameData\\maps\\`, `GameData\\help\\`, and, for the complete original file set, `GameData\\binks\\`.
5. In Aurora, add `Hdd1:\\Games\\StrongholdHD\\` as a scan path or launch `StrongholdHD.xex` from the file manager. In XeXMenu, browse to the same folder and launch `StrongholdHD.xex`.
6. The release contains exactly one executable, `StrongholdHD.xex`; CI validates XEX2 magic, section/import inventory, retail-import safety and SHA-256.


## 2.2 Stage original owner HD audio and Bink files (local only)

The exact owner-supplied 23-volume Stronghold HD archive has a metadata-only audit:
- 1,933 WAV files under `fx/` (all RIFF/WAVE headers valid);
- 41 original music `.raw` streams under `fx/music/` (all 41 are referenced by the pinned Stronghold.exe);
- 95 BIK files under `binks/` (95/95 stream metadata probes pass).

To add these files byte-for-byte to a local deployment, first extract all 23 verified RAR volumes to `$HD_EXTRACT`, generate the metadata audit against the pinned `ARHIVE_LOCK.json`, and run:

```sh
python3 tools/research/audit_hd_source_media.py \
  --root "$HD_EXTRACT" \
  --lock ARHIVE_LOCK.json \
  --output "$HD_EXTRACT/hd-source-media-audit.json" \
  --revision "owner-local" \
  --rar-tested

python3 tools/release/stage_hd_owner_media.py \
  --source-root "$HD_EXTRACT" \
  --audit-json "$HD_EXTRACT/hd-source-media-audit.json" \
  --data-root "${DEPLOYMENT}/StrongholdHD/GameData"
```

The staging tool copies the verified original files to `GameData/fx/` and `GameData/binks/` without re-encoding, checks every SHA-256 before and after copying, refuses conflicting destination files, and writes `HD_MEDIA_SHA256.json` plus `HD_MEDIA_SHA256SUMS.txt`. It records four additional music filenames referenced by the PE but absent from this archive: `demopiece 22k.raw`, `german_easter1.raw`, `stainedglass3.raw`, and `strhld2_22k.raw`.

**This is local asset staging, not audio/video runtime integration.** The 41 RAW stream format remains unproven; no music playback is claimed. WAV language/event mapping is not proven, so the presence of `fx/speech/` files does not establish Russian voice coverage. The current XEX still has no Bink playback path. Keep the staged payload and resulting installation ZIP in owner-controlled local storage; do not upload them to the public repository or its public CI artifacts. The staging tool does not change G6's open status.

### Optional 720p front-end background from a legally owned video

The XEX checks for `GameData\\bake\\frontend-background-720p.shbe` before the original TGX-derived front-end art. This file is a single still frame baked from a user-owned HD MP4/BINK source or HD PNG artwork; it is **not** video playback. Use `--source-video` for BINK/MP4/AVI or `--source-image` for a still PNG/BMP/JPEG. Generate it locally, outside the public repository/release, with:

```sh
python3 tools/bake/video_frame_to_shbe.py \\
  --source-root "$PRIVATE_ASSET_ROOT" \\
  --manifest "$PRIVATE_ASSET_ROOT/SHA256SUMS.txt" \\
  --manifest-sha256 "$EXPECTED_MANIFEST_SHA256" \\
  --source-video "path/inside/private/source/front_end_background.mp4" \\
  --timestamp 4.0 \\
  --output deployment/GameData/bake/frontend-background-720p.shbe
```

The source video must be listed in the verified private `SHA256SUMS.txt` and be at least 1280x720. The tool does not upscale lower-resolution footage; it scales down with Lanczos when the source is larger, preserves aspect ratio with padding, writes an SHBE CRC and records the source/decoder hashes in a sidecar provenance JSON. The original video is unchanged. Keep the generated SHBE and provenance with the local deployment only; do not commit or release the original video or extracted proprietary assets.

### Original high-resolution Stronghold 1 main background (highest priority)

The source archive audit identified the genuine original file `Stronghold - MAP + GM1/gfx/SH1_Back.tgx`: **1920×1200**, 3,415,200 bytes, SHA-256 `9edc33c0dd0086c904ede608dcf4cfc87dfe000a8526f5750427862b43ce071a`. It takes priority over ED and third-party backgrounds. The deployment name is `sh1-background-720p.shbe`, and the XEX loads it before ED splash artwork and the original frontend fallback.

Generate the pinned MIT TGX reference export from the locally held, manifest-verified original:

```sh
dotnet run --configuration Release -p:NuGetAudit=false \\
  --project tools/gm1-reference/Gm1ReferenceExport.csproj \\
  -p:ReferenceCorePath="$GM1_REFERENCE_CORE" -- \\
  --tgx "$PRIVATE_ASSET_ROOT/Stronghold - MAP + GM1/gfx/SH1_Back.tgx" \\
  "$PRIVATE_ASSET_ROOT/reference/SH1_Back"
```

Pass `--tgx-reference-dir "$PRIVATE_ASSET_ROOT/reference/SH1_Back"` to the hybrid selector's `--bake` command. The TGX baker uses Lanczos downscaling, preserves aspect ratio, centers on opaque `0x101820` letterboxing, and never upscales or crops. The 1920×1200 original becomes **1152×720 content plus 64-pixel side bars** within the 1280×720 SHBE output. The SHBE sidecar records original dimensions, target dimensions, offset, source SHA-256, decoder revision and license.

### Hybrid original + Definitive Edition artwork (recommended selection)

The source audit found original Stronghold 1 frontend and victory TGX assets at 1024×768, while like-for-like ED splash, two victory screens and four credits illustrations are available at 3840×2160 (credits at 2082×1496). ED art is used only for these full-screen background/illustration roles. Original frontend panels, GM1 tiles, fonts, icons, buttons, cursors and gameplay art remain authoritative. ED CampaignMap and SiegeTrailMap images are recorded separately; they are not silently substituted into unrelated original screens.

With both source archives extracted under one private source root and all selected files listed in its SHA256SUMS.txt, run:

```sh
python3 tools/bake/hybrid_visual_sources.py \\
  --source-root "$PRIVATE_ASSET_ROOT" \\
  --manifest "$PRIVATE_ASSET_ROOT/SHA256SUMS.txt" \\
  --manifest-sha256 "$EXPECTED_MANIFEST_SHA256" \\
  --output "$PRIVATE_ASSET_ROOT/hybrid-visual-selection.json" \\
  --bake \\
  --tgx-reference-dir "$PRIVATE_ASSET_ROOT/reference/SH1_Back" \\
  --bake-dir "$DEPLOYMENT_DIR/GameData/bake"
```

Add `--bake-optional-ed` only when separately preparing ED CampaignMap/SiegeTrailMap files for screens with their own renderer. The selector verifies each source hash and dimensions; a replacement is accepted only if it is at least 1280×720 and contains at least 1.5× the original pixel count. The tool records each decision. HD sources are downscaled with Lanczos to 1280×720; aspect ratio is preserved with letterboxing and no upscaling. The selected HD splash is loaded before the original frontend fallback. Victory and credits SHBE files are prepared separately and are not falsely represented as already wired to unfinished game screens.

Full moving BINK/MP4 playback is not implemented in the current XEX. The imported frame is a static menu background until a separately tested video playback subsystem is implemented.

### 2.2 GOD package — approved install path; builder awaiting source-locked reference (M-GOD)

The project-owned install destination is approved as:

```text
Content/
└── 0000000000000000/
    └── 53545250/       # STRP — from xbox360/title-id.cmake
        └── 00007000/   # Games on Demand (GOD), content type 0x00007000
```

No GOD package is included in this release. The destination path is fixed, but the real GOD reference repository path, source commit/provenance and SHA-256 remain null in `SOURCE_LOCK.json`. The internal package format is not fabricated: a GOD directory normally contains a Content ID header file and a matching `.data/` directory with `DataNNNN` payload files/hash structures. Exact naming, header metadata, file counts, block map and hash-tree layout must be verified against a real, lawfully sourced sample before implementing the builder. Only `StrongholdHD.xex` is permitted as the executable in a package; do not fabricate a GOD container. Format references: https://consolemods.org/wiki/Xbox_360:Playing_Game_Backups and https://rrock.dev/posts/2026/09/xbox360_god_to_xex_converter/.

Once a source-locked reference exists, compare the builder output against that exact structure. Console deployment requires FreeBoot/DashLaunch with `contpatch=true`. Closure requires the package to appear in the NXE/Aurora game list, launch successfully with a recorded console log, and extraction of the single primary `StrongholdHD.xex` byte-identical to F-1 (SHA-256 match). Until then F-1 XEX2 is the only supported package format; do not rename a ZIP or treat it as GOD.

## 3. What works / what does not

The current native build is an incremental port scaffold. CI has verified host parser tests, one-record smoke, one-MAP format checks, XEX2 packaging, and the G3 reference comparison for the covered single-part GM1 tile objects.

The current renderer/build is not a finished playable Stronghold game. Do not expect complete campaign flow, full terrain rendering from verified MAP semantics, complete building/unit simulation, menus, save/load, music, sound or Bink video playback. MAP section semantics for terrain remain open. No physical FreeBoot console launch or long-duration console soak is claimed by this document; consult the release CHANGELOG and project status for exact evidence.

## 4. Legal asset handling

The release archive contains project XEX binaries and documentation only. It does **not** contain the original game's `GameData\\` directory or any original `gm\\`, `gfx\\`, `gfx8\\`, `fx\\`, `maps\\`, `help\\`, `binks\\`, `stronghold.mlb`, or `sh.tex` assets. Do not redistribute extracted/ripped game assets through this project. Copy these files only from your own legally obtained installation.

No Aurora plugin is included; the project does not own or distribute an Aurora plugin. Use Aurora's normal scan/manual-path functionality.

## 5. Integrity

- Verify the SHA-256 manifest attached to the same GitHub Release.
- The release description lists the SHA-256 hash of every downloadable Release asset.
- The release contains exactly one executable: `StrongholdHD.xex`.
- The archive's internal `CHANGELOG.md` lists hashes of the payload binaries and README. Because an archive cannot contain its own final hash without a self-referential archive rebuild, the GitHub Release description is the external hash anchor for the ZIP and every separately attached asset.

## 6. Single download source

Official downloads are published only on the GitHub Releases page for this repository. A CI artifact, commit attachment, mirror, or third-party file host is not an official release download.
