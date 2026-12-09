# StrongholdHD — verified source and runtime resource matrix

**Updated:** 2026-12-06  
**Working branch:** `main`  
**Primary executable:** `StrongholdHD.xex` only. No `default.xex` alias or diagnostic XEX is part of the release payload.

This document records the source material actually located in the user's ChatGPT Library and the public GitHub `ARHIVE/` folder. Proprietary archives and game binaries remain source inputs; they are not copied into the public build artifacts.

## 1. Primary source archives

| Source | Archive bytes | SHA-256 | Verified contents |
|---|---:|---|---|
| Stronghold HD | 132,672,590 | `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82` | 918 files; 247,952,164 unpacked bytes; 179 MAP, 180 GM1, 534 TGX |
| Stronghold 2001 | 91,185,404 | `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95` | 859 files; 171,999,740 unpacked bytes; 63 MAP, 199 GM1, 503 TGX, 53 WAV |
| Stronghold DE | 166,014,178 | `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3` | 794 files; 223,897,650 unpacked bytes; 173 MAP, 212 PNG, 405 HTML, 2 CSS, 2 TTF |

All three Library archive SHA-256 values were checked against the existing source-lock records. RAR contents were read through libarchive. The entry totals include directory records; the file counts above exclude directories.

### Intended use

- **HD** remains the executable/ABI baseline for this port because the lifted PE32 source is the HD binary. Keep HD as the data fallback wherever a DE replacement has not passed per-resource proof.
- **DE** is the first-choice donor for supplemental or replacement visual resources when its Sprite/MAP semantics match the HD runtime. Use deterministic offline conversion; never carry Unity Runtime or BC7 payloads directly into the Xbox 360 process.
- **Stronghold 2001** is secondary: use it only when a required compatible resource is absent from both DE and HD, or for original-edition comparison. Do not replace the HD executable with the 2001 executable.
- GitHub `ARHIVE/` contains 23 HD source volumes, 21 HD VIDEO volumes, 8 DE asset volumes, 20 DE texture-stream volumes, and the separately pinned `Resources.rar`. The DE source set is RAR5-validated and extracted in CI: 4 `.assets`, 3 `.resS`, 153 Texture2D, 83,203 Sprite and 765 AudioClip objects. All 83,203 Sprite records and non-null local texture references resolve. The 20-volume stream extracts the missing `resources.assets.resS` sidecar (1,141,102,800 bytes); all 19 main BC7 texture payloads decode successfully in UnityPy. DE contains no native legacy GM1/TGX/MAP files: its graphics are Unity Texture2D/Sprite atlases. The separate `Resources.rar` contains Unity built-in resources only. Full DE campaign BGM and Russian speech/media are still absent from the supplied DE inputs.

## 1.1 DE installed-data completeness audit — 2026-12-06

The owner-supplied `ARHIVE/Assets DE.part01.rar` … `part08.rar` set is a **partial installed-data subset**, not the complete DE installation:

| Extracted item | Bytes | Verified identity / purpose |
|---|---:|---|
| `resources.assets` | 118,850,160 | Unity serialized file; SHA-256 `d55e013682c45818c70b111ec1616cc1f1fc7c4acd88aa94321ca892dd5abfe7` |
| `globalgamemanagers.assets.resS` | 3,948,032 | Present; SHA-256 `2d655ae2c5d6547faf7796542ea892399fd3d1a60ad905e6d5d80d48318cf6f2` |
| `sharedassets0.assets.resS` | 8,294,400 | Present; SHA-256 `4f2f521f80ef2072a89dfa0409ea30f93a7e794360259ec800b97bf287e6e226` |
| `resources.resource` | 13,723,104 | FSB5 audio sample bank; SHA-256 `008dd93f5b796832baccb07398d5e3462c1aec337d8982805c6c29a1c060d868` |
| `resources.pak` | 7,234,202 | SHA-256 `3a7eec7fe51921a1531f3d934dc6885720b5c7c38b7198db34ade25ea24e6902`; matches the official depot's `Plugins/x86_64/VuplexWebViewChromium/resources.pak` (6.90 MiB), not a Unity texture sidecar |

UnityPy inventory: 4 `.assets` files, 2 `.resS` sidecars, 153 Texture2D, 83,203 Sprite and 765 AudioClip objects. All 83,203 Sprite records and non-null local Sprite→Texture2D references resolve. The 765 AudioClip ranges cover `resources.resource` completely and export to WAV (76,130,512 bytes total, 1,119.345785 seconds). This FSB5 set is short-form effects/voice/ambience; it does not contain the full long-form campaign score.

### Missing DE atlas payload

Nineteen main 4K/8K atlas textures use Unity texture format ID 25 (BC7) and refer to the absent `resources.assets.resS`. Their combined referenced ranges contain 1,140,850,688 bytes and extend to offset 1,141,102,800; no range overlap was found. UnityPy cannot decode any main atlas pixels without that sidecar. The other two present `.resS` files belong to different serialized files and cannot be substituted.

SteamDB's public base depot record for Stronghold: Definitive Edition (depot 2140021, build 23677345, updated 4 August 2026) lists `Stronghold 1 Definitive Edition_Data/resources.assets.resS` at **1.06 GiB**. The same depot lists 41 `StreamingAssets/Music/*.wav` files (576.14 MiB total) and 173 `Assets/GUI/Video/**/*.webm` files (255.42 MiB). Those paths are not present in the supplied 8-volume subset. The 7.2 MB `resources.pak` is listed by SteamDB beneath VuplexWebViewChromium, confirming it is not the missing texture sidecar. See [base DE depot 2140021](https://steamdb.info/depot/2140021/).

### Russian voice/media source reference

SteamDB separately lists Russian-language depot 2140028 (build 18858814; last public update 15 July 2025; 779.99 MiB), containing 1,310 WAV files (361.45 MiB) and 199 WebM files (285.81 MiB), including `Assets/GUI/Speech/AI`, `InMission`, `Insults`, `Names`, `Peasants`, `Scribe`, `Story`, `Troops` and `Tutorial` folders. This is an inventory reference for the Russian voice/localized media source, not a content-integrity or language-quality verdict. It is not present in the supplied `Assets DE` RAR and its older manifest must be compared to the owner's installed game before any files are promoted. See [Russian language depot 2140028](https://steamdb.info/depot/2140028/).

**Required source intake before DE art/audio promotion:** owner-provided `resources.assets.resS`; `StreamingAssets/Music/`; and, where Russian speech/video is needed, the matching installed Russian `Assets/GUI/Speech/` and `Assets/GUI/Video/` assets. Do not download, synthesize, rename or substitute proprietary payloads from metadata references. Every imported file still needs SHA-256, container/CRC, format, and Xenos-compatible offline-conversion/pixel/audio oracle checks. No DE asset has been runtime-promoted.

## 1.2 DE Sprite suffix vs legacy GM1 index candidates — 2026-12-06

A metadata-only comparison was run against all 83,203 parsed DE Sprite records and the six previously validated legacy GM1 global-ID ranges. Numeric Sprite suffixes use a candidate 1-based index convention only; they are **not** accepted as production crosswalks without per-record pixel and semantic validation.

| DE Sprite group | DE Sprite count / suffix set | Legacy GM1 global range | Candidate result |
|---|---:|---:|---|
| `tile_land8` | 512; exact suffixes 1–512 | 0–511 (512 records) | Exact count and suffix set; candidate `global_id = suffix - 1` |
| `tile_chevrons` | 512; exact suffixes 1–512 | 512–1023 (512 records) | Exact count and suffix set; candidate `global_id = 511 + suffix` |
| `tile_goods` | 1,032; exact suffixes 1–1032 | 6215–7246 (1,032 records) | Exact count and suffix set; candidate `global_id = 6214 + suffix` |
| `tile_sea8` | 1,159; suffixes 1–1864 | 1024–2083 (1,060 records) | Only 355 suffixes in 1–1060; 705 expected suffixes absent and 804 suffixes above range |
| `tile_cliffs` | 65; suffixes 1–66 | 5717–5765 (49 records) | 48 expected suffixes match; suffix 33 missing; 17 extra suffixes 50–66 |
| `tile_land3` | 195; suffixes within 1–315 | 5838–6152 (315 records) | 195 suffixes match; 120 expected suffixes absent |

The three exact candidate groups contain 2,056 Sprite records. Across all six legacy-mapped families there are 3,475 Sprite records; the other tile-prefixed Sprite groups add another 10,000 records not covered by these six ranges. Each compared Sprite group is packed under `AllTileSprites`; rectangles are 64 px wide with varying heights. That geometry is not proof of legacy GM1 pixel identity.

**Verdict:** `INDEX_CANDIDATE_NOT_PROVEN` for tile_land8, tile_chevrons and tile_goods; `PARTIAL_OR_EXPANDED_NAMESPACE_NO_DIRECT_CROSSWALK` for sea8, cliffs and land3. No DE Sprite or GM1 asset has been promoted. Required next proof: decode exact DE atlas pixels once `resources.assets.resS` is validated, compare every candidate Sprite against its GM1 record including alpha/offset/padding, then test sampled MAP global IDs. Report SHA-256: `7d74da30cea4b9fe8b0620b5f751d041556a70e97f1702ddbd847b31560c5120`.

## 2. Executable identity — never mix editions

| Input | Bytes | SHA-256 | PE identity |
|---|---:|---|---|
| HD `Stronghold.exe` | 2,787,616 | `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` | PE32/i386; ImageBase `0x00400000`; entry VA `0x005394D4`; 14 imported DLL descriptors; 185 imports |
| 2001 `Stronghold.exe` | 2,352,416 | `03ab4f6078420f0e659e3ba30b030fe5cdd000ec1469ff11f104e05711bd79bd` | Different PE32/i386 binary; not interchangeable with HD |

The HD executable hash is pinned in `tools/stronghold_hd_recomp_prepare.py`. The pinned `pc_decomp_strhld` reference configuration expects a different 4,755,456-byte executable and a different hash. Its function addresses/seeds must not be applied to this 2,787,616-byte HD binary. The project-specific HD profile is the valid path.

The HD image has no base-relocation directory and is marked relocations-stripped; the runtime must preserve the preferred fixed image base. The current PE32 mapper/loader, bounded guest memory, x86 CPU state, dispatch and Win32 HLE modules are now linked into the primary target. The bootstrap remains dormant until entry-point lifting, import/SEH coverage and differential execution gates are closed.

## 3. Verified shared resource fixtures

| Resource | Bytes | SHA-256 | Use |
|---|---:|---|---|
| HD `data/gm/tile_land8.gm1` | 366,384 | `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7` | Stable GM1 decoder/atlas fixture |
| HD `data/maps/mission0.map` | 713,666 | `ab7fe991204080f7c24dd6188fe8f59f08e7f208e458ef0c84902c65c62674d4` | Stable MAP parser fixture; identical in the 2001 archive |
| HD `data/gm/interface_buttons.gm1` | 865,320 | `98fb83fa515868ff8db0edec5eda1eb56196dd67e914f64cda03a25e8619e8de` | HD UI asset |
| HD `data/gfx/SH1_Back.tgx` | 3,415,200 | `9edc33c0dd0086c904ede608dcf4cfc87dfe000a8526f5750427862b43ce071a` | HD background/visual asset |

The shared MAP/GM1 hashes are fixture identities, not proof of terrain-to-tile semantics. The 179 HD MAP corpus is the primary world corpus. Section 1003 is a verified 80,400-entry stream; sections 1005 and 1045 remain raw candidates and must not be assigned undocumented terrain/height meanings.

## 4. Russian HD runtime text — use the V3 overlays

The original HD archive's `sh.tex` and `stronghold.mlb` are English source resources. The selected Russian V3 package in the Library provides the validated replacements:

| Runtime file | Bytes | SHA-256 | Validation |
|---|---:|---|---|
| `data/sh.tex` | 201,022 | `f5aead3ae23b6e167af0ddfa1a22abeaa5d5ba57162ae6487701121084ab02ae` | 249 sections; 2,874 indexed records; 2,861 populated; 2,804 records contain Russian Cyrillic; 7,688-byte tail preserved |
| `data/stronghold.mlb` | 81,526 | `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55` | 384 physical records; 209 populated Russian records; 175 empty; 16 zero-padding bytes |

The V3 package reports successful physical-boundary and SHA-256 validation. Its 33 HD-only MLB translations still need editorial proofreading. Runtime readers for MLB, text encoding, SH.TEX, locale, campaign, main-menu and dialog strings are now part of the primary CMake source list; live UI call-site binding and physical font/glyph verification are still outstanding.

**Do not use** the older `locale_ru.shlc` catalog from the 2026-12-05 localization candidate: it targets a 3,178-slot original-edition corpus, not this HD file's 2,874 indexed slots.

## 5. Verified baked Xenos atlas

- Source: `tile_land8.gm1`, 512 TYPE_TILE records.
- Baked image: 512 × 577 SHBE.
- File: `tile_land8-atlas.shbe`, 1,181,720 bytes.
- SHA-256: `ba793bebac36dc25fb0caa24b0fe93963ec62e40cfef85c739c4e903aeea5d24`.
- The corrected 577-row atlas is the accepted build; the older 576-row atlas is rejected because of clipping.

The SHBE atlas is a rendering fallback/asset bake. It does not by itself establish the original game's full terrain, object or building semantics.

## 6. Runtime and controller code now consolidated on main

A selective source import from the tested `integration/gamepad-native-v6` snapshot was applied to `main`: 286 source, test, tool and engineering-document files. This was a file-level import, **not** a branch merge. It preserved all 45 tracked `ARHIVE/` files; no proprietary archive was moved, deleted, renamed or altered.

The imported primary-target code includes:

- PE32 image mapping/loading, guest address space/memory/heap, x86 CPU state/flags, guest call/return and dispatch;
- Win32 import binding, Kernel32 HLE, User32/DirectDraw adapters, clock and SEH models;
- exact-hash Stronghold HD function-lift scaffolding and the pinned pcrecomp Xenon ABI patch;
- HD text readers and Russian text runtime modules;
- MAP/GM1/TGX readers, persistent GM1 scene and native MAP-world access;
- C17 gamepad V6 routing, RTS simulation/build-preview and native gameplay bridge.

The source snapshot's Fast Track GATE-A completed host tests, static analysis, pinned XSDK/SDL-xenon preparation and XEX2 build successfully (run `47585232373`, source branch commit `ecd72e5e0110f6d6ad6cbf38e6c91d17944ca0b9`). Its primary XEX was 811,008 bytes, SHA-256 `c2c629f1dc7c3ccced7c5e898008c00668136e9604f2b965c8c92ecc516907c5`, Title ID `0x53545250`, two libraries and three sections. This is build evidence only, not a playable game or physical-console test. A fresh Fast Track run on the updated `main` is required to validate the imported files in the single-XEX release path.

## 7. Release and validation boundary

- Primary target and release executable: `StrongholdHD.xex` only.
- No `default.xex` copy, K1–K4 diagnostic XEX or Xenia-profile XEX is part of the release payload.
- No original guest entry-point execution has yet been confirmed.
- No complete 185-import Win32 environment, full SEH/x87/SSE coverage, playable RTS loop, complete gamepad-to-original-engine binding, complete Russian UI, save/load, physical Freeboot/RGH boot, or GOD/STFS package is claimed.
- Owner-authorized source archives remain in GitHub `ARHIVE/` and are pinned by `ARHIVE_LOCK.json`. CI verifies their exact Git blob identities and separately checks that no RAR payload enters a JTAG/GOD release package. No source archive is moved to private storage or deleted.


## 8. Fresh byte-level cross-corpus comparison (2026-12-06)

A fresh SHA-256 comparison was run across every extracted file in the three current Library archives. This supersedes path-count assumptions from the older HD archive.

### HD ↔ Stronghold 2001

- 748 same-path files; 741 byte-identical; 7 same-path files changed.
- 170 HD-only paths; 111 2001-only paths.
- The 7 changed same-path resources are `gfx/edge_military_1280r.tgx`, `gfx/startup screen.tgx`, `gm/interface_buttons.gm1`, `sh.tex`, `stronghold.cfg`, `Stronghold.exe` and `stronghold.mlb`.
- Of the 63 unique 2001 MAP contents, **all 63 are present in HD**: 54 at the same path and 9 with renamed paths. HD has 41 additional unique MAP contents beyond the 2001 corpus.
- Nine renamed map-content matches were verified by SHA-256: Monteriggioni, Leeds, Wartburg, Windsor 1070, Guadamur, Gluecksburg, Castell Y bere, Javier and Heidelberg. HD has English/Russian filename aliases for several of these; the bytes are identical.

### HD ↔ Stronghold DE

- The path layouts differ, so same-path overlap is zero; content hashes reveal **95 shared unique MAP contents**.
- DE contributes **78 unique MAP contents not present in HD**; HD has 9 unique MAP contents not present in DE.
- The DE corpus contains 173 MAP files and 173 unique map hashes. Some of its files are exact content matches under different paths/names; the DE-only 78 are candidates for an optional supplemental map library after parser and metadata validation.
- No GM1/TGX/PNG byte-identical matches were found between the current HD and DE archives.

### Stronghold 2001 ↔ Stronghold DE

- 56 unique MAP contents are shared; 7 2001 MAP contents are not in DE; 117 DE MAP contents are not in 2001.

### Integration decision

1. Use HD as the primary game and campaign data corpus.
2. Do not copy the 2001 MAP corpus separately into the HD game: its 63 unique map contents are already represented in HD. Retain the 2001 archive for its 53 WAV files and for original-edition comparisons.
3. Treat the 78 DE-only maps as optional additional content, not replacements for HD campaign maps. First validate their MAP section layout, object references, terrain IDs and metadata against the HD runtime parser.
4. Use DE's 212 PNG and 405 HTML files as supplementary high-resolution visual/help sources; do not assume they are direct GM1/TGX replacements.


## 9. DE primary atlas sidecar recovered and decoded — 2026-12-06

This section supersedes the earlier statement that `resources.assets.resS` was absent. The public repository's owner-supplied 20-volume candidate set was tested and extracted by GitHub Actions; the extracted filename and role are now confirmed.

| Evidence | Result |
|---|---|
| Source set | `ARHIVE/resources.assets.part01.rar` … `part20.rar` |
| Stored RAR volume bytes | 482,761,644; all 20 parts present |
| RAR format / integrity | RAR5; 7-Zip test PASS (`Everything is Ok`) |
| Extracted file | `resources.assets.resS` |
| Extracted bytes | 1,141,102,800 |
| SHA-256 | `b1be1f22cf61a5a1e0a8b7c33d41ad0ab57dba5c5e54f8b1d29581dc3bec9b69` |
| UnityPy | 1.25.4; metadata scan PASS |
| Main BC7 atlas streams | 19/19 pixel-decode PASS |
| Stream bounds | All 19 ranges in bounds; 0 overlaps; 252,112 unreferenced/alignment bytes |
| Runtime promotion | None |

The successful audit is GitHub Actions run [47630127213](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47630127213), source commit `0c647c1904f5eeb9f830decae3b1ca56569b8f50`. Metadata/log artifact ID `15978999871`, ZIP 7,474,211 bytes, SHA-256 `521944bd58b931725ad94b42b831b04c3c16675471dc6439c7b4748a78c58f47`; extracted game payloads were not uploaded. The JSON report SHA-256 is `5d4adbbebf193a170b38e38ca73f81ae2e7eb99cb0ff0d40e030c4b63845a16e`.

The combined DE working set contained 20 files / 1,699,272,377 bytes, including 4 Unity `.assets` files, 3 `.resS` sidecars, 153 Texture2D objects, 83,203 Sprite objects and 765 AudioClip objects. All 83,203 Sprite records parsed without errors and all non-null local Sprite→Texture2D references resolved. All 765 AudioClip resource ranges were valid, contiguous, non-overlapping and exported to WAV with zero extraction errors (76,130,512 output bytes; 1,119.345785 seconds).

The 19 main BC7 Texture2D streams are: `treeSprites`, `treeSprites_m`, `AllTileSprites`, `anims1Sprites`, `anims1Sprites_m`, and paired base/`_m` textures for `body1Sprites`, `body2Sprites`, `body4Sprites`, `body5Sprites`, `body7Sprites`, `body8Sprites`, and `body13Sprites`. They are 4K×8K or 8K×8K and decode through UnityPy. Their source ranges total 1,140,850,688 bytes and end at byte 1,141,102,800. There are no overlapping ranges; the remaining 252,112 bytes are prefix/alignment gaps, not failed atlas payloads.

### Updated Sprite→legacy GM1 candidates

The newly available atlas pixels unblock the next validation stage. Metadata still shows exact 1-based suffix/count agreement for:
- `tile_land8`: 512 Sprites, suffixes 1–512;
- `tile_chevrons`: 512 Sprites, suffixes 1–512;
- `tile_goods`: 1,032 Sprites, suffixes 1–1,032.

The other compared groups remain non-isomorphic to the legacy GM1 record counts: `tile_sea8` 1,159 vs 1,060, `tile_cliffs` 65 vs 49, and `tile_land3` 195 vs 315. These are still **index candidates only**, not accepted global-ID mappings. No pixel-by-pixel comparison to HD GM1 records, MAP semantic validation, or Xenos conversion has yet been completed.

The audit workflow has now been extended to export PNG crops and exact Sprite metadata for these six groups. That follow-up artifact is pending; it is intended for deterministic pixel/geometry comparison and offline conversion research. No DE art has been promoted into the runtime.

### Separate `Resources.rar` candidate

The standalone `ARHIVE/Resources.rar` also passed RAR5 testing and extraction. It contains only `Resources/unity default resources` (4,832,808 bytes) and `Resources/unity_builtin_extra` (419,172 bytes). It remains an unpinned candidate outside the 72-volume source lock; its identity/role must be registered separately before being treated as a locked source input.


## 10. Stronghold HD VIDEO source media audit — 2026-12-06

The owner-supplied 21-volume `ARHIVE/Stronghold HD VIDEO.part01.rar` … `part21.rar` set passed full RAR5 CRC testing and extraction in GitHub Actions run [47630859498](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47630859498) (job `146022828223`). The exact source-set identity is pinned in `ARHIVE_LOCK.json`; no media payload was uploaded or committed.

| Metric | Result |
|---|---:|
| RAR volumes / stored bytes | 21 / 509,536,128 |
| Extracted clips / bytes | 174 / 520,665,295 |
| Total duration | 861.458 s (14.36 min) |
| Video codec / rate | VP8 / 30 fps (174/174) |
| Resolutions | 348×348 (33), 368×368 (65), 720×720 (33), 1920×1080 (20), 3840×2160 (18), plus 5 other high-resolution clips |
| Audio streams | Vorbis (131) + Opus (1); 132 clips with audio, 42 video-only |
| Probe errors | 0/174 |

The corpus includes 17 building clips, 59 character clips, 16 events, 39 story clips, 20 victory clips, 16 defeat clips and 7 root-level videos. The media audit artifact is metadata-only: artifact ID `15979327796`, 32,516 bytes. All individual file sizes, paths, SHA-256 hashes, durations, codecs, resolutions and stream tags are recorded in the local/source audit report.

**Integration decision:** keep the clips as source inputs, not active runtime files. The current `StrongholdHD.xex` has no VP8/WebM playback path; direct WebM copy is rejected. If these clips are required by the original HD flow, convert them offline to a verified Xbox 360-compatible media format or an appropriate baked animation representation, and test A/V sync and frame pacing before adding them to a release. Do not add a heavy runtime WebM decoder. No clip has been runtime-promoted, and no gameplay/release gate changed.


## 12. DE Sprite crop export: index candidates only, geometry crosswalk still open

GitHub Actions run `47630963482` exported 2,056/2,056 selected DE Sprite PNG crops with zero errors. Artifact ID `15979359637` (25,480,116 bytes; SHA-256 `29806c0ca6a5a52bac34abe94aa9018e70264c797eada0f52f364de255907821`) contains the full metadata report, candidate index report, exact Sprite crop manifest and PNGs. The crop manifest preserves each Sprite's rect, pivot, offset, texture rect, atlas rect offset, UV transform, Texture2D name and RGBA/PNG hashes.

| Unity Sprite group | Exported crops | Candidate HD GM1 range | Numeric coverage | Status |
|---|---:|---:|---:|---|
| `tile_land8` | 512 | 0–511 | 512/512 suffixes | `INDEX_CANDIDATE_NOT_PROVEN` |
| `tile_chevrons` | 512 | 512–1023 | 512/512 suffixes | `INDEX_CANDIDATE_NOT_PROVEN` |
| `tile_goods` | 1,032 | 6215–7246 | 1,032/1,032 suffixes | `INDEX_CANDIDATE_NOT_PROVEN` |
| `tile_sea8` | 1,159 | 1,024–2,083 (1,060 expected) | 705 expected suffixes missing; 804 outside range | No direct crosswalk |
| `tile_cliffs` | 65 | 5,717–5,765 (49 expected) | 1 missing; 17 outside range | No direct crosswalk |
| `tile_land3` | 195 | 5,838–6,152 (315 expected) | 120 missing | No direct crosswalk |

A simple same-index nearest-neighbor/crop comparison against the existing 512-record HD `tile_land8.gm1` reference did not validate direct pixel identity. This is not a final semantic rejection: Unity sprites are 64×37–41 and carry individual pivot/offset metadata, while the HD GM1 tile objects are 30×16–18 with a separate vertical tile offset. The correct comparison must reconstruct geometry and use the recorded Unity metadata; suffix arithmetic alone is insufficient.

**Disposition:** retain HD GM1 as the active runtime fallback. DE atlases remain offline-conversion candidates pending a geometry-aware per-record pixel crosswalk and MAP global-ID semantic validation. No DE art is runtime-promoted; no G2/G3/G6 or gameplay/release gate changed.


## 13. DE MAP section 1002 — six-domain GM1 global-ID crosswalk PASS

The 173 DE MAP payloads from `Stronghold_DE_MAPs_only.zip` (92,868,364 bytes; SHA-256 `5d4bd54ed5e00b43741ea69586ff1555fd7812f99afbbeb08253680c9574e8c6`) were independently run through the repository's MAP container/section decoder. Every file passed section-1002 decompression and CRC validation; each section contained 80,400 little-endian uint16 values (160,800 bytes).

- Maps: **173/173 PASS**; cells: **13,909,200**; unique values: **1,000** (including zero); minimum 0; maximum 6,421; unmapped unique values: **0**.
- Every unique value falls into one of the six executable-derived HD GM1 global record domains. Aggregate use:

| HD GM1 resource domain | Global ID range | Unique IDs used | Cells | Unused records in range |
|---|---:|---:|---:|---:|
| `tile_land8.gm1` | 0–511 | 62 | 4,908,086 | 450 |
| `tile_chevrons.gm1` | 512–1023 | 512 | 3,487,652 | 0 |
| `tile_sea8.gm1` | 1024–2083 | 349 | 821,206 | 711 |
| `tile_cliffs.gm1` | 5717–5765 | 31 | 4,587,938 | 18 |
| `tile_land3.gm1` | 5838–6152 | 15 | 20 | 300 |
| `tile_goods.gm1` | 6215–7246 | 31 | 104,298 | 1,001 |

- Tool provenance: `map_corpus_probe` binary SHA-256 `133d7e39b1774b26dcded459da232603fe872aab664378510d83e933343e6180`, artifact ID `15975665129`, source commit `8d1481867fca814a2f77345b9cb13b5f9b93f9d6`; its synthetic regression test passed. The probe validates section size, decompression and CRC before counting values.
- Full per-map counts are in the local report `de_map_section1002_crosswalk.json` (88,191 bytes; SHA-256 `89ff11ac1829fe84911b52ab20e60abc5e3e9033d691e6d58e356692e5cdd8ec`).

**Interpretation:** this confirms the DE MAP section-1002 global-ID domains and the six legacy HD GM1 resource ranges. It does **not** prove that Unity Sprite suffix `n` equals GM1 local record `n-1`. The Sprite numeric groups remain index candidates only; their pivots, offsets, atlas geometry and actual pixels must be crosswalked before DE assets are substituted. HD GM1 remains the active runtime fallback. No gate closed.

## 10. DE Sprite ↔ HD GM1 pixel-order audit — 2026-12-06

The combined DE/HD pixel audit completed successfully in GitHub Actions run `47632258767`. All source RAR tests, DE Unity extraction, 19/19 BC7 atlas decodes, 3,475 Sprite crop exports, HD GM1 extraction, C record exports and comparison steps passed. The HD archive yielded 180 GM1 files; only metadata and comparison results were uploaded.

Artifact ID `15979594369`, 7,983,448 bytes, SHA-256 `38daeca7452a6c1fc130e79ad5c171a425840eec773e48d393721412953d2cc4`. Crosswalk JSON: 379,909 bytes, SHA-256 `b98e01e49340cf0542ab95dc28087b6a59e691f056caf61c8f8dbc3a2a22446b`.

### Results

| DE Sprite family | HD GM1 source | Same-index result | Shuffled baseline | Verdict |
|---|---|---:|---:|---|
| `tile_land8` | type 3, 512 records | RGBA MAE 34.25 | 39.88 | 14.1% better; candidate order signal |
| `tile_chevrons` | type 5, 512 records | RGBA MAE 46.60 | 53.56 | 13.0% better; 32/32 random permutations worse |
| `tile_goods` | type 3, 1,032 records | Not pixel-compared | — | Multipart composition unresolved |

For `tile_land8`, the fitted global geometry probe used crop `x=3,y=4,width=60` followed by 2× downscale to the 30px GM1 width. Mean alpha IoU was 0.751. For `tile_chevrons`, mean alpha IoU was 0.662; the best simple orientation varied by record. Both families had zero exact RGBA matches (0/512), so the result is a statistical order signal only—not a pixel-exact crosswalk or accepted runtime mapping.

The three HD GM1 source identities were verified:
- `tile_land8.gm1`: 366,384 bytes, SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`.
- `tile_chevrons.gm1`: 509,016 bytes, SHA-256 `3922f7240d20eabf79153563d92275a191595841d2ab204a6cb3926c5dab113a`.
- `tile_goods.gm1`: 1,053,252 bytes, SHA-256 `098e1a60834da0d6aa8e838009f67d94fde73bc38a587cea67bb2e7d8f0bc4b7`.

### Required next validation

1. Derive the correct per-Sprite scale, pivot, offset and UV transform for `tile_land8` and `tile_chevrons`; do not use the fitted crop as a production transform.
2. Validate the proposed local-index→global-ID mapping against real DE MAP section-1002 placements and an independently rendered scene.
3. Export `tile_goods` multipart records individually and as composed groups; 1,032 records / 258 multipart roots remain open.
4. Only after those checks, define a deterministic offline conversion to the Xbox runtime resource format. HD GM1 remains the fallback.

No DE assets were promoted into the runtime. No gameplay/release gate was closed.

## 11. Per-record DE/HD GM1 geometry probe — CI in progress

A second, more detailed crosswalk probe is now running. It compares 2,056 DE Sprite crops with 2,056 HD GM1 records in `tile_land8`, `tile_chevrons`, and `tile_goods`. Unlike the earlier global-average probe, it uses per-record scale/translation fitting and reports alpha silhouette IoU, colour metrics, source offsets, part/parts and direction metadata.

- `tile_land8`: uses the validated C `dump_c_tiles` output (base diamond + TGX overlay) as the pixel oracle; the generic exporter is used only as a metadata companion.
- `tile_chevrons`: uses type-5 ARGB1555 per-record decode.
- `tile_goods`: exports type-3 per-record overlay images. These are individual parts, not the full 258-root composed objects; do not treat this as a completed multipart conversion.
- Corrective commits: manifest key `record`→`index` (`55c7c65...`), Bash array expansion (`a1e3fc9...`), strict C `-Werror` formatting (`60919bd...`). Earlier CI runs failed on those implementation issues, not on asset compatibility.
- Full audit run `47633366954` is IN_PROGRESS; focused crosswalk run `47633366904` is PENDING. The outputs will be inspected before any per-family mapping is accepted.

No asset conversion or runtime promotion is authorized by this probe alone. HD GM1 remains fallback; all gameplay/release gates remain open.



## 14. Expanded Stronghold HD source media set — 23-volume RAR5 audit v2 (2026-12-06)

The larger owner-authorized source set in `ARHIVE/Stronghold HD.part01.rar` … `part23.rar` is distinct from the smaller `Stronghold HD.rar` in Library. The smaller 132,672,590-byte archive contains no WAV/RAW/BIK; the expanded GitHub set contains the media-bearing portion of the HD source tree.

**Source integrity:** 23 volumes / 561,339,346 stored bytes; RAR5 CRC test and extraction both PASS. Extracted inventory: 2,913 files / 815,099,160 bytes. Per-file SHA-256 hashes and path records are retained in the metadata-only CI audit; the archive volume identities are pinned in `ARHIVE_LOCK.json`.

| Resource class | Available in expanded HD source | Validation | Runtime status |
|---|---:|---|---|
| WAV | 1,933 files / 242,008,374 bytes | 1,933/1,933 RIFF/WAVE headers valid | Not runtime-wired |
| WAV under `fx/speech/` | 1,251 files / 224,572,082 bytes | Included in the 1,933 valid WAV total | Language and event mapping not proven |
| Other FX WAV | 682 files / 17,436,292 bytes | Remaining WAV partition; 1,251 + 682 = 1,933 | Not runtime-wired |
| Miles music RAW | 41 files / 301,611,820 bytes | Every archive RAW basename is referenced by the exact HD PE | Encoding not yet identified |
| BIK video | 95 files / 74,163,216 bytes | ffprobe 95/95 PASS; 485.724958 seconds total | No Bink/Xenos presentation path |
| Bink Audio | 41 of the 95 BIK clips | Bink Audio RDFT, 22,050 Hz; 36 stereo + 5 mono | Not runtime-wired |

### WAV formats

The 1,933 WAV headers divide into: 1,094 × 22,050 Hz mono PCM16; 713 × 22,050 Hz mono IMA ADPCM; 101 × 22,050 Hz stereo IMA ADPCM; 18 × 22,050 Hz stereo PCM16; 6 × 44,100 Hz stereo IMA ADPCM; and 1 × 44,100 Hz mono PCM16. These are header-format classifications, not proof that the current XEX can decode/play them. Do not infer Russian language from the `fx/speech/` directory name.

### Miles RAW coverage and callsite

The exact source PE32 (SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`) contains 45 unique music RAW names. The expanded archive contains 41, and all 41 are referenced by the PE (no unreferenced archive RAW files). Four PE references are absent from the archive:

- `demopiece 22k.raw`
- `german_easter1.raw`
- `stainedglass3.raw`
- `strhld2_22k.raw`

The exact HD guest function at `0x00467A80` calls `AIL_open_stream` at `0x00467BE0`. It passes `HDIGDRIVER=[EBX+0x04]`, the filename from caller argument `[ESP+0x14]`, and `stream_mem=0`; later calls set stream volume (`0x00467C71`), loop count (`0x00467C8B`) and start the stream (`0x00467C96`). This path does **not** explicitly set the sample format. Therefore the 41 RAW files must not be assumed to be PCM or passed directly to XAudio2 until the Miles stream format and buffer/callback semantics are recovered.

### Bink name coverage

The PE contains 221 unique BIK path references, while the expanded archive contains 95 BIK clips. All 95 supplied clips pass ffprobe. Section 15 records a 95/95 same-stem crosswalk from those supplied BIKs to the separate HD VIDEO WebM set; this does not prove that the BIK/WebM names cover the PE's 221 references. A complete filename-to-PE reference crosswalk is still open. The 41 Bink Audio RDFT streams and 54 video-only clips remain source evidence, not a working player. The archive is incomplete relative to the PE's video-name table.

### CI and artifact evidence

- Audit workflow: `47632881547`, run number 7, PASS.
- Metadata-only artifact: `15980521790`, ZIP 336,764 bytes, SHA-256 `3b5e89260c0d973aed8d067887f95c8ef81b37d477c7f7aad9b43a396ccda025`.
- Audit JSON: 2,474,602 bytes, SHA-256 `fe93f7014d412ec3fb2a05e6359099b10f576321b39627b30c5aedda8aedb130`.
- Miles callsite sidecar: 50,710 bytes, SHA-256 `49aabfc99fbd3be21c01431a46a5de5259012db2abbf7c003d9dcbef76c1388a`.

A local-owner staging tool (`tools/release/stage_hd_owner_media.py`) and hash/path-safety regression tests are present. The private JTAG package workflow change in PR #111 now invokes the exact audit and stages the 1,933 WAV / 41 RAW / 95 BIK payloads byte-for-byte into `GameData`, with a SHA-256 manifest and a second verification pass. PR #111 is still under CI validation; the repository is public, so the private release job is guarded and no proprietary media package has been generated from this public repository. Staging is not playback: the current XEX still has no completed Miles sample/stream or Bink/Xenos presentation path.

### Resource priority

1. HD original GM1/TGX/MAP and the available HD WAV/RAW/BIK are the HD runtime baseline; source media must be selected by explicit PE filename/event mapping and a SHA-256 manifest.
2. DE Unity atlases and 765 Vorbis clips are supplementary offline-conversion donors only; they are not direct GM1/PCM substitutes.
3. The separate HD VIDEO set (174 VP8/WebM clips) is a supplementary transcode/reference set, not the original Bink bank and not directly playable by the current XEX.
4. Stronghold 2001's 53 WAV files remain secondary fallback/reference only.

**Gate decision:** source intake/integrity and metadata inventory PASS; G6 runtime SHA-256 loading, original event/language mapping, Miles RAW decode, Bink rendering/audio synchronization and Xenon memory/performance remain OPEN. No game or release gate closes on inventory alone.

## 15. HD VIDEO WebM ↔ expanded HD BIK crosswalk — 2026-12-09

A filename-stem crosswalk was computed from two independent metadata-only CI audits:

- HD expanded source: 23-volume RAR5 set, 95 original `binks/*.bik` files, source audit artifact `15980521790` (workflow run `47632881547`).
- HD VIDEO: 21-volume RAR5 set, 174 `.webm` clips, source audit artifact `15979327796` (workflow run `47630859498`).

### Exact filename coverage

| Result | Count |
|---|---:|
| Original HD BIK files | 95 |
| HD VIDEO WebM files | 174 |
| BIK basenames with a same-stem WebM | **95 / 95** |
| WebM files without a BIK basename | 79 |
| BIK files without a WebM basename | 0 |

All 95 matching pairs are candidates for high-resolution offline decode/reference work. This is a filename relationship, not byte identity or proof of pixel/timing equivalence.

### Format and timing differences

- Every WebM video stream is VP8 at 30 fps. The 174 clips include Vorbis (131) or Opus (1) audio streams; 42 are video-only.
- The 95 matched WebM files total 366,460,559 bytes; their 95 BIK counterparts total 74,163,216 bytes.
- The BIK video streams are predominantly 128×128 (91 clips), with three 640×292 and one 280×200. The WebM counterparts are usually higher resolution: 58 at 368×368, 32 at 348×348, and five larger-format clips.
- Matched clip duration differs by no more than 0.1 s for 91/95 pairs. Four pairs exceed that threshold: `fireplace_01` (0.400 s), `sn_vict2` (0.350 s), `st34_mill` (0.353 s), and `wf_vict2` (0.117 s).
- Audio tracks are not interchangeable: among the 95 matched pairs, 51 WebM files have Vorbis while the BIK has no audio stream, 40 pair Vorbis with Bink Audio RDFT, one pairs Opus with Bink Audio RDFT, and three have no audio in either version.

### Integration decision

1. Preserve the original BIK byte-for-byte in the HD GameData path; this remains the correct file for the original PE32 Bink calls.
2. Keep the 174 WebM files as offline conversion/reference inputs. VP8/WebM is not a runtime format supported by the current XEX.
3. Use the 95 exact stem pairs to build a trace-driven frame/timing crosswalk for a future Xenos-native animation path. Any conversion must preserve frame cadence, crop/scale behavior, loop semantics, and audio synchronization.
4. Do not copy WebM over BIK, rename it with a `.bik` extension, or treat near-equal durations as sufficient equivalence. The current no-video Bink fallback still means that staging BIK files alone does not provide playback.
5. The 79 unmatched WebM files remain unbound until their real HD code/resource references and presentation semantics are recovered.

No WebM or BIK decoder/playback path is promoted by this audit. The metadata artifacts contain no proprietary media payloads.
