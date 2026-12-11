# Audited Stronghold HD repository subset and HD VIDEO staging

This document describes the **pinned public repository archive subset**, not the complete Stronghold HD installation. The 23-volume `ARHIVE/Stronghold HD.part*.rar` set is CRC-tested and extracted into an ephemeral CI workspace. Its original HD PE32 identity is pinned separately; Windows executable/library modules are excluded from GameData and the original PE32 is preserved only as `Stronghold.exe.bin` for provenance.

## Verified repository HD subset

The latest successful audit of the current subset reports:

- 2,908 byte-identical non-executable assets, 811,371,397 bytes.
- **104 MAP, 180 GM1 and 527 TGX**.
- Original `Stronghold.exe`: 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.

The separate owner-supplied Library archive `Stronghold HD.rar` is a larger source set and inventories **179 MAP, 180 GM1 and 534 TGX**. It is not part of the public 23-volume archive staging job. Therefore this repository staging set is short by **75 MAP and 7 TGX** relative to that Library inventory. Do not describe this repository subset as complete HD GameData, and do not package it as the complete game. The full Library source must be made available through an authorized private source path and independently reconciled by SHA-256 before the full-corpus gate can pass.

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

The full Library archive header inventory identifies a `gfx` directory with **513 direct files**. The HD owner-media staging policy also preserves WAV files under `fx/` and RAW music under `fx/music/`. Xbox 360 FATX allows at most **240 directory entries** per folder, so filename aliasing alone is insufficient. The layout builder shards direct files of an over-limit directory into deterministic child folders while preserving any existing sibling subdirectories. The `gfx` files become `gfx/g0001`, `gfx/g0002` and `gfx/g0003`; `fx` direct WAV files are sharded similarly while the original `fx/music` directory remains visible. `gm` and `maps` contain 180 and 179 files respectively and remain unsharded.

The path map is now version 3. Each TSV row contains the original CP1251 logical path, ASCII physical FATX path, and original file size. The runtime maps normal file opens to physical locations and virtualizes `FindFirstFileA/FindNextFileA` for a sharded directory, returning the original logical filenames and sizes rather than exposing generated shard-folder names. The mapping table is capped at 64 KiB and the builder rejects a layout whose calculated physical directory entry count exceeds 240.

This is covered by:
- Python regressions with 513 synthetic TGX files; expected shard sizes **240 / 240 / 33**, byte-identical copies, and a mixed directory that retains its original child directory while sharding direct files.
- C regression for CP1251 lookup, reverse mapping, logical directory enumeration, shard identification and size parsing.
- JTAG release packaging assertions for manifest v3, the 240-entry directory limit, and the 64-KiB table cap.

The full Library archive itself has only been header-inventoried in this runtime; a complete extraction and full-content FATX staging run against all 918 Library files has not yet been performed. The repository's public archive subset CI can prove only the partial source set described above.
