# Stronghold (2001) — base/HD source and Russian localization audit

**Date:** 2026-12-04  
**Scope:** read-only comparison of the user's original Stronghold 2001 and Stronghold HD archives, DE visual source inventory, and validation of the native MLB reader. No source archive or game payload was modified or committed.

## 1. Source archive locks

| Archive | Bytes | SHA-256 |
|---|---:|---|
| `Stronghold 2001.rar` | 91,185,404 | `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95` |
| `Stronghold HD.rar` | 102,000,652 | `0307d70549c3dd84aa90d0dc28cf0d7536d77daa69d65dda016b1313845aa54e` |
| `Stronghold DE.rar` | 166,014,178 | `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3` |

Archives are immutable source inputs. They are read-only inputs for inventory, extraction to separate working directories, comparison and hash verification.

## 2. Original 2001 and HD resource comparison

The extracted original tree contains 859 files (171,999,740 bytes); the HD tree contains 837 files (196,148,918 bytes). Paths were compared case-insensitively to account for Windows directory casing.

| Comparison | Count |
|---|---:|
| Paths present in both trees | 748 |
| Common files byte-identical by SHA-256 | 741 |
| Common files with different bytes | 7 |
| Original-only files | 111 |
| HD-only files | 89 |

The seven changed common files are:

| Resource | Original bytes | HD bytes | Interpretation |
|---|---:|---:|---|
| `gfx/edge_military_1280r.tgx` | 59,820 | 60,032 | Military screen-edge artwork |
| `gfx/startup screen.tgx` | 357,440 | 421,804 | Startup artwork |
| `gm/interface_buttons.gm1` | 833,808 | 865,320 | Interface button atlas |
| `sh.tex` | 205,026 | 201,000 | Text resource container |
| `stronghold.cfg` | 451 | 451 | Configuration |
| `Stronghold.exe` | 2,352,416 | 2,787,616 | Windows executable; not an Xbox build input |
| `stronghold.mlb` | 56,454 | 86,206 | Localized mission-description table |

### Actual in-game sprite resource finding

- The main `gm/` directories contain 180 common GM1 files. 179 are byte-identical; the only changed file is `interface_buttons.gm1`.
- Consequently, the HD archive does **not** provide higher-resolution replacements for the main building/unit/terrain GM1 atlases. The existing building, wall, workshop and unit sprite collections remain original-resolution resources.
- The common `gfx/` resources are also largely identical: 481 shared names, 479 byte-identical and two changed. HD-only additions are predominantly additional screen-edge resolutions and `SH1_Back.tgx`, not building/unit sprite sheets.
- The DE archive's 3840×2160 files used by the V5 add-on are full-screen/static visual sources. They are not evidence of new gameplay-world sprites or animated unit/building atlases.

**Engineering decision:** keep the V5 SHBE images as optional artwork. Do not label static backgrounds as HD gameplay graphics, and do not overwrite original `gm/`, `gfx/`, `gfx8/` or `maps/` resources. A genuine HD world-art upgrade requires separately authored/licensed replacement sprites, plus proven GM1 collection/frame metadata and MAP-to-resource lookup.

## 3. Russian mission-description source

The original archive contains a Russian `stronghold.mlb`:

- Size: 56,454 bytes.
- SHA-256: `3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114`.
- Header word: 1000.
- Physically bounded records: 359.
- Populated Russian strings: 176.
- Empty records: 183.
- Trailing zero padding: 4 bytes.

The HD archive's `stronghold.mlb` is English:

- Size: 86,206 bytes.
- SHA-256: `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401`.
- Header word: 1000.
- Physically bounded records: 384.
- Populated English strings: 209.
- Trailing zero padding: 16 bytes.

The 177 common metadata keys include all 176 populated Russian entries; the HD file adds 33 further populated keys. The pinned MIT Sourcehold reference identifies MLB as the localized mission-description table. This proves a usable Russian mission/narrative source, **not** full menu, HUD, help, subtitle or unit-name localization.

The source text dump remains a private working artifact and is not part of the public repository.

## 4. Native MLB reader correction

The previous `asset_probe.c` treated the header word 1000 as an exact record count and attempted 1000 reads. That ran beyond both real files. The replacement reader:

- Counts complete records by validating the physical 18-byte record header and UTF-16LE payload bounds.
- Retains the header word as an upper bound rather than treating it as the observed record count.
- Validates UTF-16 surrogate pairs and accepts only a short all-zero partial-record tail (up to 17 bytes).
- Keeps source text as UTF-16LE bytes; code must decode byte order explicitly on Xenon/PowerPC.

Local strict host compilation and tests passed. The reader also opened both extracted real files:
- Original Russian: `status=OK, header_word=1000, records=359, padding=4`.
- HD English: `status=OK, header_word=1000, records=384, padding=16`.

The native XEX now links the reader and the asset probe logs the physical record count. This is parser integration only; the full Russian UI text pipeline and glyph/layout validation remain open.

## 5. Current visual/runtime evidence

The user reports a private **Stronghold HD Visual Add-on V5** containing 16 SHBE assets (54,771,477 bytes; SHA-256 `27528b34b5983f11a5342f117d98d42f7c610ab3a32f738dc62fb119684de282`) and a Quick Test package (31,803,811 bytes; SHA-256 `2017584bc1c83bff8e36b7bd00862b04656548056b9d49d6edc00e8172609c01`). These are recorded as user-reported build facts; the packages were not imported into this repository.

Separately, PR #27 Fast Track run [47385909754](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47385909754) passed its Xenia original-`mission0.map` preview profile: 40 one-second windows, minimum 59.963 FPS, maximum frame 17.659 ms, zero freezes over 50 ms, zero physical-memory growth. The run's XEX SHA-256 was `7c40d92a342920dc1849ee80aeaafcc6b2cdd46d3845414c8fa5e7e534bd5b96`; it is a separate CI artifact from the user-reported Quick Test XEX hash.

No physical Xbox 360 mission acceptance is claimed. Xenia preview success is diagnostic/render evidence, not gameplay acceptance.

## 6. Remaining work

1. Add resource-key mapping and a localization catalogue for every front-end, HUD, help, mission and unit string. The 176 Russian MLB strings are the starting source, not the whole localization.
2. Trace MAP tile/object fields to verified GM1 resource collections and frame/UV metadata before assigning gameplay-world sprite IDs.
3. Add a real sprite/animation atlas pipeline for original assets and project-created or redistributable HD replacements. The HD Edition archive is not a higher-resolution source for the main GM1 world atlases.
4. Orchestrate economy, construction, workers, unit orders, combat and scripted objectives into the first complete playable campaign mission.
5. Validate the XEX and package on physical Freeboot/RGH/JTAG hardware; only then expand acceptance to all campaigns/modes and enable optional HD overlays.
6. Before public release, move private payloads out of the public Git tree and clean the complete Git history and release artifacts. Do not alter the archive bytes while development continues.

**Verdict:** the native asset reader now accepts the actual Russian and HD English MLB files, but full Russian localization, HD gameplay-world art, complete mission simulation, physical-console acceptance and the full campaign set remain unfinished.


## 7. Public Git source-location clarification

The user-provided [main/ARHIVE folder](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/tree/main/ARHIVE) currently contains 23 public `Stronghold HD.partNN.rar` volumes totaling 561,339,346 bytes, despite the existing README/lock metadata saying payloads were removed. The separate private Library `Stronghold HD.rar` is 102,000,652 bytes and is not assumed to be the same archive set. During development these public base files are treated as immutable and unchanged by PR #27. The draft PR guard rejects changes to protected source payloads; the archive-lock workflow must be reconciled before ready/merge/release. Per user instruction, preserve the archives during development; handle Git tree/history/artifact cleanup during release preparation.


## 7. Original Russian `sh.tex` — full sectioned text source

The original Stronghold 2001 `sh.tex` was decoded using the pinned Sourcehold parser's UTF-16LE and 249-section boundary convention.

| Source | Bytes | SHA-256 | Physical sections | Records | Non-empty | Empty | Native Unicode Cyrillic records | Cyrillic-bearing records after source decoding |
|---|---:|---|---:|---:|---:|---:|---:|---:|
| Original 2001 | 205,026 | `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110` | 249 | 3,178 | 2,927 | 251 | 2,825 | 2,825 |
| Library HD variant | 201,000 | `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e` | 249 | 2,874 | 2,861 | 13 | 0 | 2,759 |

The original 2001 file stores Russian text as native UTF-16LE: 2,825 records contain Unicode Cyrillic across 204 of 249 sections. The separately supplied 201,000-byte Library HD variant is **not English-only**: its Cyrillic was stored as Windows-1251 bytes widened into 16-bit code units. A full CP1251 decode identifies 2,759 Cyrillic-bearing records across 204 sections (74,707 Cyrillic code units). It also preserves Unicode punctuation above U+00FF, including U+2013, U+2014 and U+2026. Fifteen sections use a terminal-string form with only the final UTF-16 NUL WORD and no additional zero WORD; that boundary is now supported only when the NUL occupies the exact end of the section.

Therefore both resources contain Russian text in different encodings. **Runtime source decision updated by the project owner:** Stronghold HD is the selected game base, and the exact 201,000-byte CP1251-widened HD `sh.tex` (SHA-256 `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`) is the authoritative runtime text table. The original 2001 205,026-byte UTF-16LE file remains a comparison/reference source only; do not substitute it for the selected HD resource. The 230 named section IDs come from Sourcehold's MIT-licensed `TextSection` enum (commit `779cc325103148eb85f1ae16790c196d50d5059e`); the final 19 sections remain numeric-only.

The native parser now indexes all physical records with bounds checks, detects either UTF-16LE or CP1251-widened text at file level, preserves Unicode punctuation, validates UTF-16 surrogate pairs, exposes section+record lookup, detects Cyrillic in either encoding and converts text to UTF-8. The asset probe reports the selected encoding. **Binding all 249 section tables to menus, HUD, help pages, building/unit labels and actual drawing remains to be implemented and physically validated.**

A preliminary scratch count was superseded by the final aligned UTF-16LE pass; the table above is the authoritative count.


## 8. Russian-vs-English source identity at runtime

The public CI Xenia job currently stages the original installer from the historical `ARHIVE/Stronghold.partNN.rar` set. Its extracted `sh.tex` is 201,000 bytes, not the verified private original-Russian 205,026-byte file. Treat the CI result only as MAP/renderer evidence; it does not establish Russian text loading.

The privately verified original Stronghold 2001 files are:
- `sh.tex`: 205,026 bytes, SHA-256 `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110`.
- `stronghold.mlb`: 56,454 bytes, SHA-256 `3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114`.

The HD `stronghold.mlb` remains an English mission-text table, but the Library HD `sh.tex` is Russian CP1251-widened text, not English. Its verified SHA-256 is `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`; the original 2001 Unicode-Russian `sh.tex` remains `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110`. The runtime status check now recognizes native UTF-16LE Cyrillic and CP1251-widened Russian. It logs the encoding as `UTF16LE` or `CP1251_WIDENED`; `russian_ui_text_found` means the validated text resource contains Cyrillic after decoding, while `russian_mission_text_found` means validated MLB records contain Cyrillic. The XEX overlay shows both independently and displays the decoded `T_MAIN_MENU[5]` label when available.

Do not claim which exact resource is running in Xenia until the staged `sh.tex` SHA-256 is logged and matched against a verified source manifest. A Cyrillic-positive runtime flag proves readable Russian text, not exact asset provenance. This remains separate from the original MAP render profile.

## 9. Final runtime text-source selection — owner decision

This section supersedes any earlier sentence in this historical audit that calls the original-edition `sh.tex` the canonical runtime file.

- **Selected game base:** Stronghold HD.
- **Selected runtime `sh.tex`:** 201,000 bytes; SHA-256 `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`; 249 sections; 2,874 records; CP1251-widened Russian text; 2,759 Cyrillic-bearing records across 204 sections.
- **Selected runtime `stronghold.mlb`:** HD-structure Russian candidate, 81,526 bytes; SHA-256 `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55`; 384 records, including 209 populated Russian records.
- **Reference-only original `sh.tex`:** 205,026 bytes; SHA-256 `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110`. Do not replace the selected HD `sh.tex` with this file.

A 2,927-entry `locale_ru.shlc` found in the localization candidate bundle was compiled from the 3,178-slot original `sh.tex`, not from the selected 2,874-record HD `sh.tex`. It is therefore not safe to deploy against the selected HD runtime source. Keep it as a separate original-source catalog until a new HD-keyed catalog is generated and validated. The currently integrated native direct `sh.tex` reader remains the compatible path for the selected file.

The 81,526-byte MLB output supersedes the older 80,842-byte MLB candidate for runtime staging. Its strict structural verifier is `tools/localization/verify_hd_ru_mlb.py`; the former candidate's verifier is retained separately as `verify_hd_ru_mlb_80842_legacy.py`. The 33 HD-only translations still require editorial proofreading.

