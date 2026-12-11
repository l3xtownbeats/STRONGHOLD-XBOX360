# Audited Stronghold HD repository subset and HD VIDEO staging

This document describes the **pinned public repository archive subset**, not the complete Stronghold HD installation. The 23-volume `ARHIVE/Stronghold HD.part*.rar` set is CRC-tested and extracted into an ephemeral CI workspace. Its original HD PE32 identity is pinned separately; Windows executable/library modules are excluded from GameData and the original PE32 is preserved only as `Stronghold.exe.bin` for provenance.

## Verified repository HD subset

The latest successful audit of the current subset reports:

- 2,908 byte-identical non-executable assets, 811,371,397 bytes.
- **104 MAP, 180 GM1 and 527 TGX**.
- Original `Stronghold.exe`: 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.

The separate owner-supplied Library archive `Stronghold HD.rar` is a larger source set and inventories **179 MAP, 180 GM1 and 534 TGX**. It is not part of the public 23-volume archive staging job. Therefore this repository staging set is short by **75 MAP and 7 TGX** relative to that Library inventory. Do not describe this repository subset as complete HD GameData.

The separate Library archive has now been fully extracted through RAR5-capable `libarchive` into a private local workspace and independently staged as a **GameData-only package**. Its RAR5 read/CRC pass reported **918 source files / 247,952,164 bytes**; the original PE32 matched its pinned SHA-256; the final physical GameData tree contains **918 files / 247,586,835 bytes** with exact 179/180/534 MAP/GM1/TGX counts. All **916 FATX path-manifest records** were verified after aliasing by exact size and SHA-256. The FATX map contains **87 reversible aliases** (all map filenames), is **5,106 bytes**, and the largest directory contains **513/4,096** entries, so no directory sharding is applied. The private ZIP contains 920 files including its README and audit receipt and passes its CRC test. It intentionally contains no XEX, WAV/RAW/BIK or HD VIDEO WebM payload; it is not bootable or a final game release. The Library payload remains local/private and is not uploaded to public GitHub Actions artifacts.

## Staged HD owner media

- **1,933 WAV, 41 RAW and 95 BIK** (2,069 files; 617,783,410 bytes) from the 23-volume repository HD archive.
- Every staged file is hash-manifested.
- The audit records four PE-referenced RAW names absent from this supplied archive: `demopiece 22k.raw`, `german_easter1.raw`, `stainedglass3.raw` and `strhld2_22k.raw`. Do not synthesize or silently substitute them; resolve them against the full HD source and PE references.

## Additional HD VIDEO source set

All **174 WebM** files from the separate 21-volume `Stronghold HD VIDEO` archive are CRC-tested and extracted for source audit. The set totals 520,665,295 bytes; ffprobe finds audio streams in 132 clips and no audio stream in 42 clips. The WebM originals are kept under `GameData/video-source/` so the runtime cannot mistake them for already-supported Bink files.

These assets are **source-only**. WebM/VP8/Vorbis/Opus playback is not implemented or promoted in the Xbox XEX. BIK and RAW playback are also unverified; file staging does not prove an audio/video runtime.

## Runtime status

Staging and hashing source files does not connect every subsystem to the game loop. The current XEX does not yet demonstrate a complete original campaign/mission runtime, AI, economy, construction, units, save flow, original guest bootstrap, or full audio/video playback. Host tests, archive extraction and XEX compilation must not be reported as proof of playable gameplay.

## Source and distribution policy

The public workflow checks the 73 pinned owner-authorized archive volumes and README, extracts the source set only into ephemeral runner storage, and removes the extracted payloads before the job ends. No proprietary source archives or staged GameData are uploaded as public Actions artifacts.

The JTAG GameData release remains private-source-only. Stronghold 2001 and Definitive Edition data are not replacements for original HD assets. A supplemental donor resource may be considered only after format/semantic checks, conversion if required, and byte/pixel-level comparison against the appropriate HD source; original HD data remains the baseline.

## Xbox 360 FATX layout compatibility

The fully extracted separate Library archive contains **513 direct files in `gfx`**, 180 in `gm` and 179 in `maps`. The Xbox 360 FATX directory entry limit is **4,096 files and subdirectories per directory**. Therefore, the 513-file `gfx` directory does **not** require sharding and remains in its original flat directory layout. The optional deterministic sharding path is retained only for a source directory that actually exceeds the configured 4,096-entry FATX limit; it also preserves existing child directories such as `fx/music`.

The physical path layout uses conservative ASCII-safe components up to 37 characters because the Homebrew App Store writes temporary `.part` filenames during installation. Original CP1251 guest paths are preserved in a reversible path map; the runtime resolves file opens to physical filenames and maps directory enumeration back to the original logical names. The full Library content has been extracted, counted and SHA-256 verified locally; the source archive and resulting GameData remain private.

The path map is version 3. Each TSV row contains the original CP1251 logical path, ASCII physical path and original file size. It remains capped at 64 KiB. Regression coverage includes:
- A 513-file `gfx` directory that stays unsharded under the production 4,096-entry limit, with byte-identical staged files.
- An explicitly lower test threshold that exercises deterministic optional sharding and verifies 240/240/33 grouping, mixed directories and preservation of `fx/music`.
- C regression for CP1251 lookup, reverse mapping, logical directory enumeration, shard identification and size parsing.
- JTAG release assertions for manifest v3, the 4,096-entry FATX directory limit and the 64-KiB mapping-table cap.

