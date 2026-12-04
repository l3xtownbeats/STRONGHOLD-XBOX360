# Local dual delivery: GOD + standalone XEX

This tool prepares the two required local install formats plus an optional third USB/FAT32 loose tree from one verified game tree:

- D1: D1_GOD/Content/0000000000000000/53545250/00007000/<ContentID> plus its paired .data/DataNNNN directory.
- D2: D2_XEX/Stronghold360/default.xex, StrongholdXbox360.xex and data/, with the two XEX files byte-identical.
- D3: D3_USB/Content/0000000000000000/53545250/00007000/default.xex + data/, byte-identical to D2 and checked against the FAT32 per-file limit.
- PACKAGE_MANIFEST.json records the source manifest hash, XEX hash, title/content IDs, xVerter commit, source inventory and GOD parity evidence.
- SHA256SUMS.txt covers every output file.

## Source requirements

Provide a complete, legally owned, normalized original Stronghold 2001 data tree. --asset-root must contain:

```text
asset-root/
  SHA256SUMS.txt
  data/
    stronghold.mlb
    sh.tex
    delete.ani
    hand.ani
    jester.ani
    sword.ani
    gm/
    gfx/
    gfx8/
    fx/
    maps/
    binks/
    help/
```

The layout follows the original Stronghold data layout documented by Sourcehold and additionally requires the original text table and all four animation metadata files. The source checksum file must cover every file under data/. Pass its independently recorded digest as --source-manifest-sha256 and record the edition plus immutable source location using --source-label and --source-provenance. The packager also requires the measured minimum corpus counts from the historical original installer inventory: 63 MAP, 180 GM1, 500 TGX, 95 BIK and 1,900 WAV files. Missing stronghold.mlb, sh.tex, fx/, or binks/ is a hard failure. A partial MAP+GM1+TGX pack is not a full-game source tree.

This is a private local packaging workflow. D1 GOD and D2 standalone XEX are the required release targets; D3 USB/FAT32 is an additional loose-file copy. It does not retrieve assets, include mods over the original base, modify the source tree, write NAND/flash, or publish proprietary assets.

## Create the original source manifest

Before running the local package builder, create a stable SHA-256 manifest from the complete local original installation:

```bash
python3 tools/release/create_source_manifest.py \
  --asset-root /path/to/complete/stronghold-source \
  --output SHA256SUMS.txt \
  --jobs 8
```

Record the printed manifest SHA-256, source edition and immutable provenance separately. The generator hashes all regular files under `data/`, rejects symlinks, never modifies source files and refuses to overwrite an existing manifest. It is not a virus scanner; scan the source archive and extracted files before running it.

## Pinned builder

The GOD builder is xVerter 1.5.0, MIT, commit 41e4bc75977a2e864c2faca0fa1e7943de7daf28. Install the pinned source into the Python environment used for packaging:

```bash
python3 -m pip install \
  'git+https://github.com/blank-query/xverter.git@41e4bc75977a2e864c2faca0fa1e7943de7daf28'
```

The packager refuses a different xVerter version. xVerter builds the GOD SVOD container from the same directory tree used for the standalone XEX, verifies the complete GoD SHA-1 hash tree, then the packager extracts the resulting GOD and compares every path and SHA-256 against the standalone tree.

## Build both formats

```bash
python3 tools/release/build_dual_delivery.py \
  --asset-root /path/to/complete/stronghold-source \
  --source-manifest SHA256SUMS.txt \
  --source-manifest-sha256 <64-hex-manifest-sha256> \
  --source-label 'Stronghold 2001 retail v1.0' \
  --source-provenance 'owned original installation; source archive commit 71d3638a' \
  --xex build-xbox360/StrongholdXbox360.xex \
  --output-dir /path/to/output/Stronghold360-Dual
```

--output-dir must not exist; the tool builds in a temporary sibling directory and atomically renames only after all checks pass. The original source tree is read-only. On missing files, bad checksums, wrong TitleID, wrong content type, xVerter mismatch, GOD hash failure, GOD extraction failure or tree mismatch, packaging returns non-zero and removes only its private staging directory.

## Install / launch

**D3 USB/FAT32:** copy D3_USB/Content/0000000000000000/ to the USB root's Content/0000000000000000/. The loose game tree is inside 53545250/00007000/; launch default.xex manually from Aurora or XeXMenu. The packager rejects any file larger than 4 GiB - 1 byte; it does not pretend to split files without runtime segment support.

**D2 standalone XEX:** copy D2_XEX/Stronghold360/ to Hdd1:\Games\Stronghold360\ or USB and launch default.xex from Aurora or XeXMenu.

**D1 GOD:** copy D1_GOD/Content/0000000000000000/ into the console's Content/0000000000000000/ location. The expected game content directory is 53545250/00007000/. Aurora can scan GOD content. Microsoft dashboard discovery uses the standard title/content-type path.

**RGH/JTAG autoboot:** DashLaunch Default can point to Hdd:\Games\Stronghold360\default.xex. Save launch.ini on HDD. Keep a recoverable dashboard path/button. The package does not modify console settings.

**BadUpdate:** this packager does not create after_patch.xex or claim BadUpdate autoboot support. That route requires its own verified loader/acceptance.

**Live profile:** do not sign into Xbox Live while running unsigned homebrew.

## Acceptance boundary

A green local packager proves all three delivery trees contain the same files and the GOD's internal hashes verify. It does not prove:

- the XEX boots on a physical Xbox 360;
- the full game simulation is implemented;
- the first campaign mission is playable;
- GOD mounts and launches on an actual Freeboot console;
- audio, video, save/load, eight-hour soak or gameplay FPS pass.

M-GOD and v1.0 remain pending until the project's fail-closed gates receive a source-locked reference sample and physical console evidence. The generated D1/D2 outputs include proprietary game data and are for private local use only; do not upload them to public GitHub, CI artifacts or public releases.