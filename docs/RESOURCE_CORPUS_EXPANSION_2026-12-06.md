# Resource corpus expansion — 2026-12-06

## Source intake recheck

The following user Library archives were materialized and independently re-read with libarchive's RAR5 reader. Archive SHA-256 values match the existing source-lock records. Every archive entry was processed with zero read/decompression errors; the file counts below exclude directory entries.

| Source | Archive bytes | Archive SHA-256 | Files | Extracted bytes |
|---|---:|---|---:|---:|
| Stronghold HD | 132,672,590 | `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82` | 918 | 247,952,164 |
| Stronghold DE | 166,014,178 | `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3` | 794 | 223,897,650 |
| Stronghold 2001 | 91,185,404 | `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95` | 859 | 171,999,740 |
| Streaming Assets | 8,254,261 | `35cb2f7ff0d1984177303b7383a8b914e2688d92b92c16a6ea451c68952c98e4` | 368 | 9,106,084 |

The public GitHub `ARHIVE/` source lock currently pins 23 HD volumes (561,339,346 bytes) and 21 HD VIDEO volumes (509,536,128 bytes), 44 source volumes total. These are source inputs and remain excluded from release packaging.

## Additional private add-on stage

Created `StrongholdHD_Optional_Content_Addon.zip`:

- 111,886,085 bytes; SHA-256 `ca5089c1a4ac9af6eb128396e7b0535a45efe9116a6aff4b118ee3c4792b89dd`.
- 1,045 ZIP entries, including 1,042 payload files and two documentation/manifest records plus the add-on README; ZIP CRC test PASS.
- All 1,042 payload files passed their per-file SHA-256 manifest checks; payload bytes: 114,146,017.

Contents:
- Complete HD Streaming Assets help source tree: 368 files, under `data/help/hd_streaming_source/` (HTML, images, CSS and font).
- DE supplemental source tree: 621 files, under `data/variants/StrongholdDE/source_assets/` (405 HTML pages, 212 PNG images, CSS and TTF; original folder variants preserved).
- Stronghold 2001 Super Castle Attack sound set: 53 WAV files under `data/variants/Stronghold2001/Super Castle Attack/fx/`.

Install the existing base package first, then extract this add-on into the same game directory. All paths are rooted at `data/`. These are supplemental corpora, not automatically loaded by the current title.

## Asset selection boundaries

- HD remains the primary runtime edition. Its 513 TGX, 180 GM1 and 179 MAP files remain the base corpus; Russian HD-layout `sh.tex` and `stronghold.mlb` remain the selected runtime text resources.
- The 173 DE MAP files were already accounted for in the base stage: 78 unique contents are stored separately and 95 byte-identical aliases reuse HD files through the source manifest. No DE map is silently substituted into the HD campaign.
- DE HTML/PNG/CSS/TTF and HD HTML help are now preserved in the optional add-on for a future native help renderer. The current XEX does not yet contain an HTML/CSS/TTF help browser.
- The 53 WAV files are exclusively from the Stronghold 2001 Super Castle Attack mini-game; they are not represented as the main game's complete audio bank.
- The GitHub HD VIDEO set is a separate 21-volume source corpus. Its prior source audit identified 174 VP8/WebM clips (30 fps, 861.458 seconds total). The current XEX has no VP8/WebM, H.264/AAC or Bink playback subsystem, so raw WebM files are deliberately not installed into the active `binks/` path and no FMV support is claimed.

## Current native runtime / acceptance boundary

Fast Track run `47614850623` on commit `a2f1653dafe2417e48c73d4c314d3165bdcc3a11` completed successfully for smoke, archive lock, host tests, Gate-A/XEX2, PREP-RELEASE, Xenia Canary and release-lock. Private-source Gate-B and G3 were skipped because the private source repository/commit is not mounted in CI; v1.0 publication was skipped.

The verified build artifact contains exactly one `StrongholdHD.xex`: 831,488 bytes, SHA-256 `3fdacabaf25601472200ce0aeb29f2346ba48aa0bd45b2cc69748b8c6a9c19d1`. This remains the diagnostic/native runtime scaffold. MAP ingestion and GM1 scene binding are implemented in the source, but the retained GM1 scene is not yet rasterized as the original world; the title still does not execute the original Stronghold main loop. Original menu/gameplay, economy, AI, audio, FMV, campaign completion, save/load, physical Xbox 360 launch and sustained gameplay are not accepted.

No proprietary game archives or extracted payloads were committed to the public repository. G6 and final release gates remain open.
