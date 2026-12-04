# REV.79 — verified Library source intake and current project state

**Date:** 2026-12-04  
**Repository baseline:** `main` at `15271d069e86233e090be96b089113f74c71a813`  
**Scope:** read-only intake of the three user-provided Library archives, byte-identity comparison, and current repository/CI review. No proprietary game payloads were added to this repository.

## 1. Archive integrity

The three archives in the Library folder `/Stronghold 2001` were materialized into an isolated workspace and fully extracted using libarchive. Every file's CRC32 matched its RAR directory record. Original archive files were not modified.

| Archive | Compressed bytes | SHA-256 | File entries | Unpacked bytes | Result |
|---|---:|---|---:|---:|---|
| `Stronghold 2001.rar` | 91,185,404 | `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95` | 859 | 171,999,740 | PASS |
| `Stronghold HD.rar` | 102,000,652 | `0307d70549c3dd84aa90d0dc28cf0d7536d77daa69d65dda016b1313845aa54e` | 837 | 196,148,918 | PASS |
| `Stronghold DE.rar` | 166,014,178 | `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3` | 794 | 223,897,650 | PASS |

PASS here means container extraction and CRC validation, not proof that these three archives constitute a complete original installation. Per-file SHA-256 manifests are retained in the private audit bundle.

## 2. Original vs HD

Comparison used case-insensitive normalized relative paths, file sizes and SHA-256. Files renamed between versions were additionally cross-matched by unique SHA-256.

- 748 paths are shared by name; 741 of those are byte-identical.
- 7 same-path files have different contents.
- 9 more files are byte-identical but renamed; all nine are maps whose HD filenames omit parenthesized Russian transliterations.
- All 63 original MAP contents are present in HD. HD has 104 MAP files total, including 41 additional unique map contents.

| Resource family | Original | HD | Verified result |
|---|---:|---:|---|
| MAP | 63 | 104 | 63/63 original map contents match HD; 41 additional HD maps |
| GM1 | 199 | 180 | 179 identical shared files; `interface_buttons.gm1` differs; 19 original-only |
| TGX | 503 | 527 | 500 identical shared files; 2 changed; 1 original-only; 25 HD-only |
| WAV | 53 | 0 | The original archive contains only a partial sound set |
| BIK/BINK | 0 | 0 | No video payloads in these archives |

Seven differing same-path files:

- `gfx/edge_military_1280r.tgx` — 59,820 bytes original / 60,032 HD.
- `gfx/startup screen.tgx` — 357,440 / 421,804.
- `gm/interface_buttons.gm1` — 833,808 / 865,320.
- `sh.tex` — 205,026 / 201,000.
- `stronghold.cfg` — 451 / 451.
- `Stronghold.exe` — 2,352,416 / 2,787,616.
- `stronghold.mlb` — 56,454 / 86,206.

Confirmed byte-identical reference inputs:

- `gm/tile_land8.gm1` — 366,384 bytes; SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`.
- `Maps/mission0.map` / `maps/mission0.map` — 713,666 bytes; SHA-256 `ab7fe991204080f7c24dd6188fe8f59f08e7f208e458ef0c84902c65c62674d4`.

Keep original and HD MLB/TEX/UI resources versioned separately. The two PC `Stronghold.exe` files are reverse-engineering references only; neither is the Xbox runtime and neither is to be wrapped or substituted into the XEX.

The DE archive contains 405 HTML files, 212 PNG images, 173 MAP files, 2 CSS files and 2 TTF fonts. Treat it as a separate supplemental visual/help/map corpus; do not silently substitute DE maps or interface resources for original Stronghold 1 data.

## 3. Repository source-policy inconsistency

The current public `ARHIVE/` tree returned 23 `Stronghold HD.partNN.rar` files (561,340,325 bytes) in addition to `README.md`. However, `ARHIVE/README.md` and `ARHIVE_LOCK.json` specify a metadata-only public tree where only `ARHIVE/README.md` is allowed. The root README also describes a different historical archive policy.

This is a source-policy and potential redistribution-rights mismatch. No existing archive files were changed, deleted, renamed or copied into this audit branch. Resolve storage policy separately and deliberately; retain the original source inputs privately.

`SOURCE_LOCK.json` still records `private_asset_source.status=awaiting_private_source`. The Library archive verification does not close that gate: CI still requires an immutable private repository/commit and a pinned `SHA256SUMS.txt` manifest mounted into the relevant workflows.

## 4. Current build and game integration state

The project currently contains a native XEX2 diagnostic/runtime scaffold: Xenos image rendering, original MAP preview, camera/input primitives, logging, frame sampling and resource-budget checks. Parser, GM1/TGX/SHBE, map geometry and some isolated gameplay-support modules exist.

The following are not yet certified as an integrated playable Stronghold game: economy/production, workers and job dispatch, building placement/construction progress, unit orders, combat/siege, enemy AI, mission objectives/waves, campaign/menu progression, complete save/load, final native audio/FMVs and physical-console operation. An original MAP preview is not a playable mission.

PR #27 remains open and draft. Integration Fast Track run `47390530042` completed **SUCCESS**. Smoke, host tests, static analysis, R101, pinned-XSDK build, XEX2 build, PREP-RELEASE, RELEASE-LOCK and Xenia Canary all completed successfully. G3 and real-data GATE-B were skipped because the private source was not mounted.

The completed Xenia profile used original Stronghold `mission0.map`: `XENIA_PROFILE_PASS`, 36 one-second windows, minimum window FPS 59.970, maximum frame 17,416 µs, zero frames above 50 ms, three memory samples, heap peak 1,048,576 bytes, reported physical-memory growth 0 bytes and Xenos texture peak 262,144 bytes. XEX SHA-256: `7a69d4557a97088089a2e169e3a81c941f0942ecbbcee6bc144ad817b1879125`. This is an **emulator diagnostic**, not a physical Xbox 360 result. The maximum frame (17.416 ms) exceeds the 16.67 ms target budget.

The integration branch had an earlier host-test path error (`../game/mlb_reader.c`). Commit `bc587b3f0b45b3357c989c1179c19e73e7bea7fe` changed it to repository-relative `game/mlb_reader.c`; the subsequent run's host tests and XEX2 build passed.

### MLB / TEX source-parser correction (2026-12-05)

- The original `stronghold.mlb` is now validated by physical record boundaries: 56,454 bytes, header word 1000, 359 complete records, 4 zero-padding bytes, 176 Cyrillic-bearing records.
- The HD `stronghold.mlb` is a separate English table: 86,206 bytes, 384 complete records, 16 zero-padding bytes, 209 populated strings. Both use the same bounded-record parser; header word 1000 is metadata/upper bound, not a physical record count.
- Original 2001 `sh.tex`: 205,026 bytes, SHA-256 `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110`, 3,178 records, 2,825 native UTF-16LE Cyrillic-bearing records.
- Library HD `sh.tex`: 201,000 bytes, SHA-256 `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`, 2,874 records. It is **Russian CP1251 stored as widened 16-bit units**, not English: full decoding yields 2,759 Cyrillic-bearing records across 204 sections. Fifteen sections use a terminal record with only one zero WORD exactly at the section boundary.
- The native TEX reader in PR #27 now handles both native UTF-16LE and CP1251-widened source, preserves Unicode punctuation above U+00FF, and accepts the strict terminal-section variant. Host regression coverage includes native Russian, CP1251 `Январь—`, malformed UTF-16, bounds, and terminal-record cases.
- The asset probe reports `encoding=UTF16LE` or `encoding=CP1251_WIDENED` with its TEX summary. CI now records SHA-256 values of the actually staged `sh.tex` and `stronghold.mlb`, so equal file sizes are no longer treated as proof of source identity.
- Fast Track run [47411972681](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47411972681) completed **SUCCESS** before the CP1251-aware reader change. Its Xenia guest log accepted the staged text resources: original MLB 359 records / 4 padding bytes / 176 Cyrillic-bearing strings; staged TEX 249 sections / 2,874 records / 2,759 native-Cyrillic-bearing strings / 13 empty / status OK; Russian UI and mission flags were both YES and the sample was `Покинуть Цитадель`. Xenia reported 35 one-second windows, minimum window FPS 59.958, maximum frame 17,486 µs, zero frames above 50 ms, heap peak 1 MiB and texture peak 256 KiB. This is emulator-only evidence. The exact staged `sh.tex` hash was not recorded in that run, so it cannot be equated with the independently verified 201,000-byte Library CP1251 file.
- PR #27 now adds support for both native UTF-16LE and CP1251-widened TEX, explicit encoding telemetry, and staged source SHA-256 logging. The new combined Fast Track run is queued at this audit snapshot; no PASS is claimed for the newer code yet.

The machine ledger `gates.status` is authoritative: G1 closed; G2/G3/G4/G5/G5b/G6/G7/G8/G9/G10 pending; M-GOD pending; `release_lock.final_release_allowed=false`. No physical Freeboot/RGH test or eight-hour console soak is recorded.

## 5. G2 — original MAP layer statistics (2026-12-05)

The successful C3 evidence run [47185681146](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47185681146) was re-analysed across all 63 original-install MAPs. The detailed report is `docs/G2_MAP_LAYER_63_ORIGINAL_MAP_STATISTICAL_AUDIT_2026-12-05.md` in this branch.

- All 63 maps use an 80,400-element serialized tile domain; candidate sections 1036/1037 were decompressed and CRC-checked.
- Section 1037 shows 21 byte codes across the set, 3–13 unique codes per map, and 88.38–99.31% diagonal neighbour agreement (96.180% mean).
- Bit 1 (`0x02`) is the most consistently spatially coherent: 97.859% mean neighbour agreement against an 86.004% independent baseline, +11.855 percentage points; positive excess over 1 pp in 62/63 maps.
- This is evidence of spatial structure only. It does not prove that the bit means forest, water, a terrain class, buildability or any other specific mechanic.
- The section 1001 → ordinal into the 512-record `tile_land8.gm1` interpretation is rejected. Section 1002 reaches 6,421; section 1036 reaches 62,416, so neither is a direct 512-record ordinal. The specific relationships between 1002/1036/1037 and GM1 remain unresolved.
- G2 remains OPEN until controlled original Stronghold 1 Map Editor before/after pairs, screenshots, per-cell CSV diffs and a held-out prediction prove the mapping. Cross-map statistics cannot replace a controlled experiment.

The reproducible companion CSVs and SHA-256 manifest are supplied in the local G2 audit bundle, without including source MAP/GM1/EXE binaries.

## 5. Next actions

1. Lock the original `mission0.map`, `tile_land8.gm1`, original `stronghold.mlb`, original UTF-16LE Russian `sh.tex`, and CP1251-widened HD `sh.tex` as distinct inputs with exact SHA-256 manifests.
2. Close the pending CP1251-aware host/XEX CI run; inspect runtime encoding and the actual staged text-source hashes. Do not infer source identity from 201,000-byte size alone.
3. Close G2 only with controlled original Stronghold 1 editor MAP pairs, screenshots, per-tile reports and a held-out prediction.
4. Complete independent GM1 composite/overlay differential tests, then prove MAP-layer-to-GM1 semantics before terrain rendering.
5. Integrate deterministic economy, construction, workers, unit simulation, combat, AI and mission objectives into the shared game loop.
6. Profile every memory allocator, thread, CPU hot path, Xenos render path and streaming/I/O path before VMX128 or worker-thread optimization.
7. Implement versioned and recoverable save/load; finish audio only after the correct source assets and codecs are verified.
8. Run representative scenarios and final soak on a physical Freeboot/RGH console.

**Verdict:** three Library archives pass container/CRC intake and the original/HD comparison is complete. The XEX remains a diagnostic scaffold; performance requirements remain targets, not measured physical-console achievements.
