# Stronghold HD V5 — gameplay asset correspondence audit

**Audit date:** 2026-12-04  
**Target:** Stronghold (2001) native Xbox 360 port  
**Branch:** `integration/v1-mission-xenia-fix`  
**Purpose:** determine whether the supplied Stronghold HD / Stronghold DE archives contain replacement gameplay art for original terrain, buildings, decorations, units and animations.  
**Evidence boundary:** read-only archive comparison by file path, file size, format metadata and SHA-256. This report contains no proprietary asset payloads. It does not claim that the mapped resources are integrated into the XEX.

## 1. Source identity

The three source archives were checked as separate read-only inputs:

| Archive | Bytes | SHA-256 |
|---|---:|---|
| Stronghold 2001.rar | 91,185,404 | `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95` |
| Stronghold HD.rar | 102,000,652 | `0307d70549c3dd84aa90d0dc28cf0d7536d77daa69d65dda016b1313845aa54e` |
| Stronghold DE.rar | 166,014,178 | `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3` |

V5 package:
- `Stronghold360_HD_Visual_Addon_V5.zip` — 54,771,477 bytes
- SHA-256: `27528b34b5983f11a5342f117d98d42f7c610ab3a32f738dc62fb119684de282`
- ZIP CRC: PASS. Package-root `SHA256SUMS.txt`: 40/40 PASS; `data/bake/DE_1080P_SHA256SUMS.txt`: 12/12 PASS; `data/bake/SHA256SUMS.txt`: 37/37 PASS. All 16 SHBE independently pass signature, version, kind, dimensions, pixel-count, payload-size and CRC32 checks.
- SHBE v1 RGBA8 images: 16/16 passed signature, version, dimensions, pixel-count, exact payload-length and CRC32 validation.

Quick Test:
- `Stronghold360_HD_QuickTest_XEX2_FastTrack_47385909754.zip` — 31,803,811 bytes
- SHA-256: `2017584bc1c83bff8e36b7bd00862b04656548056b9d49d6edc00e8172609c01`
- `StrongholdXbox360.xex` and `default.xex`: 532,480 bytes each; SHA-256 `ec4fe0ca154a2969da7b2d6d97aed9d4e8b4f0484ce7394abb8f77bab4783c56`; byte comparison: `cmp=0`.

The Quick Test ZIP CRC passes and its package-root `SHA256SUMS.txt` verifies all 25/25 listed files. Its nested `DE_1080P_SHA256SUMS.txt` verifies the six SHBE files but also lists six preview PNGs absent from the reduced runtime ZIP; its nested `data/bake/SHA256SUMS.txt` verifies 20 shipped files but also lists 17 absent preview/contact-sheet PNG/JPG files. This is a manifest-scope mismatch, not a ZIP CRC or runtime SHBE failure. Future Quick Test packaging should generate runtime-only nested checksum lists, or include the referenced preview files.

## 2. GM1 comparison — no HD replacements for world tiles

Source inventory and same-path SHA-256 comparison:

| Metric | Stronghold 2001 | Stronghold HD |
|---|---:|---:|
| GM1 files (`*.gm1`) | 180 | 180 |
| Common relative paths | 180 | 180 |
| Identical shared GM1 files | 179 / 180 | 179 / 180 |
| Changed shared GM1 files | 1 | 1 |
| TYPE_TILE files | 20 | 20 |
| TYPE_TILE source records | 13,264 | 13,264 |

The only changed common GM1 is `gm/interface_buttons.gm1`:
- Original: 833,808 bytes; 88 entries.
- HD: 865,320 bytes; 90 entries.
- Original entries 0–87 are identical in all 16-byte image-header fields, entry offsets, entry sizes and compressed payload bytes. HD appends entries 88 and 89.
- HD appends entries 88 and 89, each 91×91 pixels. These are additional interface artwork records, not building/unit/terrain records.
- All 20 TYPE_TILE GM1 files are byte-identical across the two archives. In particular, `gm/tile_land8.gm1` is unchanged (SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`).

**Conclusion:** this Stronghold HD archive does not provide higher-resolution replacement GM1 terrain/building/decoration collections. The two added interface entries can remain an isolated preview candidate; their action, state, UV and draw-order mapping is not proven, so they must not be wired as original menu controls by assumption.

## 3. TGX comparison — gameplay sprite payloads are unchanged

| Metric | Result |
|---|---:|
| Original TGX files (`gfx/*.tgx`) | 482 |
| HD TGX files (`gfx/*.tgx`) | 506 |
| Common relative paths | 481 |
| Common files with identical SHA-256 | 479 / 481 |
| Changed common files | 2 |
| HD-only files | 25 |
| Original-only files | 1 |

The only changed common TGX files are:
- `gfx/edge_military_1280r.tgx`
- `gfx/startup screen.tgx`

The 25 HD-only TGX files consist of `gfx/SH1_Back.tgx` plus multi-resolution screen-edge and military-edge overlays (1366, 1440, 1600, 1680, 1920 and 2560 width variants). The one original-only common-layout file is `gfx/logo2.tgx`.

The shared `chimp*`, `ST*`, animal, unit and building TGX payloads are among the 479 byte-identical common files. No replacement unit/building animation set was found in this HD TGX delta.

**Conclusion:** HD TGX additions primarily expand full-screen artwork and screen-edge variants. They do not provide a new higher-resolution set of gameplay unit/building sprites in the inspected archive.

## 4. MAP comparison — original campaign maps are byte-identical

The 63 original `.map` files were matched to the HD archive after normalizing case, Unicode and trailing localized parenthetical labels in filenames.

- Original maps: 63.
- HD maps: 104.
- Original maps matched to an HD counterpart: 63/63.
- Matched map payloads with identical SHA-256: 63/63.
- Additional HD maps: 41.

The additional HD maps expand the map collection; they are not replacements for the original 63 map payloads.

This comparison proves file identity only. It does not prove that the runtime's MAP-to-GM1 resource correspondence has been solved.

## 5. Stronghold DE PNG classification

The DE archive contains 212 PNG entries representing 115 unique file hashes; repeated Help image directory trees account for exact duplicate copies.

The six supplied 3840×2160 fullscreen sources used for V5 are:
- `CampaignMap.png`
- `SiegeTrailMap.png`
- `SiegeTrailMap2.png`
- `victory_military_small.png`
- `victory_banquet.png`
- `logo1.png` (Firefly splash)

V5 converts these to 1920×1080 SHBE v1 RGBA8 using exact 2:1 Lanczos downscale and sRGB output. Each resulting SHBE is 8,294,424 bytes, below the 8 MiB XEX whole-file read limit of 8,388,608 bytes. These are static screen images, not gameplay-map layers or sprite animations.

The DE Help directories also contain building/unit reference illustrations (for example `chimp22_archer.png`, `chimp27_swordsman.png`, `ST36_Church.png`, `ST49_Drawbridge.png`), generally around 256×256. They are useful reference material for visual comparison or a separately licensed redraw workflow, but are Help illustrations—not a complete runtime sprite atlas with frame, pivot, direction and animation metadata.

## 6. Runtime integration boundary

The current V5 runtime list cycles static SHBE artwork. It does not replace:
- original `data/gm/`, `data/gfx/`, `data/gfx8/` gameplay resources;
- terrain tile lookup or MAP section semantics;
- multipart building collections;
- unit animation frames, direction tables or attack/death state transitions;
- actual front-end menu actions or mission outcome flow.

The add-on must remain optional and must not overwrite original game files. It is a visual-preview add-on, not an HD gameplay-art replacement.

Fast Track #749 passed its host SHBE 1920×1080 decode test and XEX2 build. Its Xenia profile was an **original mission0.map preview**, not an HD-addon render test. The profile recorded 40 windows, minimum 59.963 FPS, maximum frame 17,659 μs, zero freezes over 50 ms, 1 MiB heap peak and zero physical-memory growth. It is not physical Xbox 360 acceptance.

### Runtime parser result after the bounded MLB reader update

The earlier Xenia run reported `stronghold.mlb=INVALID` after a fixed-record probe reached entry 359. That diagnosis is superseded by Fast Track [47393994867](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47393994867), whose guest log reports:

```
ASSET_MLB_SUMMARY header_word=1000 records=359 zero_padding=4 file_bytes=56454 status=OK
assets: stronghold.mlb=VALID entries=359
ASSET_RUSSIAN_STATUS ui=0 ui_cyrillic=0 mission=1 mission_cyrillic=176
ASSET_TEX_SUMMARY sections=0 strings=0 cyrillic=0 empty=0 file_bytes=201000 status=FAIL
```

The current bounded reader therefore accepts 359 physically bounded MLB records and the four-byte zero trailer; it does **not** claim that 1,000 complete records exist. The 176 Russian mission-description strings are now read and reported. The active localization blocker is the runtime `sh.tex`: this CI run stages a 201,000-byte variant, which the runtime probe rejects, and reports no Russian UI strings. The separately verified original Russian `sh.tex` is 205,026 bytes (SHA-256 `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110`); it has not yet been staged in the Xenia job, so this runtime log does not test that exact file.

The same run passed only the `original_map_preview` scope: 43 one-second windows, minimum 59.952 FPS, maximum frame 17,732 μs, zero >50 ms stalls, 1 MiB title heap peak, 0 physical-memory growth and 256 KiB Xenos texture peak. It rendered the CRC-valid 200×200 `mission0.map` mesh at 1280×720 offscreen. MAP directory enumeration returned no matches, so the successful path was the direct mission-file fallback. This is Xenia preview evidence, not gameplay or physical-console acceptance.

Read-only inspection of the supplied source archives gives a more precise MLB boundary:

| Source MLB | Bytes | SHA-256 | Leading u16 | 18-byte slots walked | Non-empty UTF-16 strings | Zero-length slots | Trailing bytes |
|---|---:|---|---:|---:|---:|---:|---:|
| Stronghold 2001 | 56,454 | 3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114 | 1,000 | 359 | 176 | 183 | 4 zero bytes |
| Stronghold HD | 86,206 | a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401 | 1,000 | 384 | 209 | 175 | 16 zero bytes |

Both files have the same apparent 14-byte record prefix, a 32-bit UTF-16 code-unit length, and a variable-length UTF-16LE string. The number of physically bounded records is not 1,000 in either source. The public Sourcehold reimplementation labels MlbFile as the file containing localized mission descriptions and reads the leading word as a loop count, but its parser does not validate failed reads or the EOF boundary. That is comparative implementation evidence, not proof that 1,000 complete records are physically present. See the pinned [Sourcehold MlbFile.h](https://github.com/sourcehold/Sourcehold/blob/779cc325103148eb85f1ae16790c196d50d5059e/src/Parsers/MlbFile.h) and [MlbFile.cpp](https://github.com/sourcehold/Sourcehold/blob/779cc325103148eb85f1ae16790c196d50d5059e/src/Parsers/MlbFile.cpp).

**Correction to the earlier interpretation:** stronghold.mlb is a localized mission-description container in the independent implementation; it is not evidence of the GM1/TGX resource-registration order. The XEX diagnostic's strict rejection is a bounded-parser issue that needs its own format investigation. It must not be used to infer or block MAP-to-GM1 correspondence.

### Russian text-source cross-check

The user-provided original Stronghold 2001 archive contains a verified Russian text pair:

| File | Bytes | SHA-256 | Host-side structural result |
|---|---:|---|---|
| Original sh.tex | 205,026 | 6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110 | 250-offset header, 249 monotonic sections, 3,178 NUL-separated strings; UTF-16LE samples decode as Russian |
| Original stronghold.mlb | 56,454 | 3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114 | 176 non-empty Russian mission-description strings in the bounded physical record walk |

The HD archive's sh.tex is a distinct variant (201,000 bytes; SHA-256 d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e). It has 249 structurally bounded sections and 2,874 strings, but Russian sample strings decoded directly as UTF-16LE are mojibake; reinterpreting low-byte code units as Windows-1251 recovers Russian examples. There are also 48 code units above 0x00FF, so a complete conversion requires a per-code-unit audit and must not use a blind byte cast.

The external [RTS Museum format notes](https://www.rtsmuseum.com/docs/en/stronghold-formats) describe sh.tex as a 250-u32-offset table followed by UTF-16 strings, and identify section 8 as building names and section 88 as unit types. Those notes corroborate the container shape, but their sample install is a separate language/build and is not a replacement for the byte-level checks above.

For the Russian port, the user-provided original sh.tex is the stronger base candidate. Do not substitute the HD sh.tex without an encoding-aware conversion and a full text-diff/character audit. The host-side parse above mirrors the section-offset/bounds rules; the exact 205,026-byte Russian file still requires a dedicated native/XEX data-load test before runtime acceptance.

## 7. Next engineering gates

1. **Separate MLB mission-text parsing from resource discovery.** Verify the meaning of the leading 1000 field and trailing zero regions against more source variants or original executable behavior. Preserve bounded reads; do not declare the file corrupt merely because a guessed count overruns EOF, and do not silently report a complete 1,000-record parse.
2. **Test the Russian sh.tex on the native runtime.** Add host fixtures for the 205,026-byte UTF-16LE source, verify all 249 section boundaries and 3,178 strings, and compare displayed Cyrillic samples. Keep the HD CP1251-in-16-bit variant separately identified.
3. **Build a resource catalog.** Record each GM1/TGX relative path, SHA-256, GM1 type, record count, entry dimensions, collection/part metadata, TGX dimensions, decoded RGBA hash and provenance. Keep unresolved resource IDs explicitly unresolved.
4. **Decode GM1 collections completely.** Preserve part headers, overlays, offsets and direction metadata. Compare pixel output against the pinned MIT reference decoder; 512-byte ground-diamond decode acceptance alone is insufficient.
5. **Recover MAP-to-resource correspondence.** Use controlled original-editor paired MAP edits and held-out validation. Do not map section 1001/1002/1036/1037 values directly to GM1 records without evidence.
6. **Identify actual gameplay sprite families.** Cross-reference the recovered catalog against chimp*, ST*, animal, effect and animation TGX resources. Only then select legal, proven replacement art or create contributor-owned redraws/upscales with explicit provenance.
7. **Create a separate runtime format and resolver.** Preserve the original asset tier and fallback; do not alter original MAP/GM1 files to fit an unverified atlas.
8. **Test the actual HD add-on in Xenia, then on physical Freeboot hardware.** Record the exact production XEX hash, add-on hash, SHBE list, frame pacing, memory, visual captures and hardware identity. A static preview cycle is not gameplay acceptance.

**Audit verdict:** V5 is internally checksum-valid and its six DE 4K static images are verified. The inspected Stronghold HD source does not supply new gameplay GM1 TYPE_TILE art or replacement unit/building TGX sprite families. The next useful work is resource-catalog recovery and MAP/GM1 correspondence—not replacing the original game-world art with these splash/map previews.
