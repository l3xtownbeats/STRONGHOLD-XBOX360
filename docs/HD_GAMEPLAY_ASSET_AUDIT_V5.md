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
- ZIP integrity: PASS; internal 89-entry SHA-256 manifest: 89/89 PASS.
- SHBE v1 RGBA8 images: 16/16 passed signature, version, dimensions, pixel-count, exact payload-length and CRC32 validation.

Quick Test:
- `Stronghold360_HD_QuickTest_XEX2_FastTrack_47385909754.zip` — 31,803,811 bytes
- SHA-256: `2017584bc1c83bff8e36b7bd00862b04656548056b9d49d6edc00e8172609c01`
- `StrongholdXbox360.xex` and `default.xex`: 532,480 bytes each; SHA-256 `ec4fe0ca154a2969da7b2d6d97aed9d4e8b4f0484ce7394abb8f77bab4783c56`; byte comparison: `cmp=0`.

The Quick Test's nested preview checksum lists include preview PNG/contact-sheet entries intentionally omitted from the reduced runtime ZIP. The package-root checksum inventory is the authoritative inventory for files actually shipped in Quick Test; future Quick Test packaging should generate a separate runtime-only nested checksum list.

## 2. GM1 comparison — no HD replacements for world tiles

Source inventory and same-path SHA-256 comparison:

| Metric | Stronghold 2001 | Stronghold HD |
|---|---:|---:|
| GM1 files | 199 | 180 |
| Common relative paths | 180 | 180 |
| Common files with identical SHA-256 | multicolumn{2}{c}{179 / 180} |
| Changed common files | multicolumn{2}{c}{1} |
| TYPE_TILE files | 20 | 20 |
| TYPE_TILE source records | 13,264 | 13,264 |

The only changed common GM1 is `gm/interface_buttons.gm1`:
- Original: 833,808 bytes; 88 entries.
- HD: 865,320 bytes; 90 entries.
- Original entries 0–87 retain identical entry dimensions, offsets, sizes and compressed-payload SHA-256 values.
- HD appends entries 88 and 89, each 91×91 pixels. These are additional interface artwork records, not building/unit/terrain records.
- All 20 TYPE_TILE GM1 files are byte-identical across the two archives. In particular, `gm/tile_land8.gm1` is unchanged (SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`).

**Conclusion:** this Stronghold HD archive does not provide higher-resolution replacement GM1 terrain/building/decoration collections. The two added interface entries can remain an isolated preview candidate; their action, state, UV and draw-order mapping is not proven, so they must not be wired as original menu controls by assumption.

## 3. TGX comparison — gameplay sprite payloads are unchanged

| Metric | Result |
|---|---:|
| Original TGX files | 503 |
| HD TGX files | 527 |
| Common relative paths | 502 |
| Common files with identical SHA-256 | 500 / 502 |
| Changed common files | 2 |
| HD-only files | 25 |
| Original-only files | 1 |

The only changed common TGX files are:
- `gfx/edge_military_1280r.tgx`
- `gfx/startup screen.tgx`

The 25 HD-only TGX files consist of `gfx/SH1_Back.tgx` plus multi-resolution screen-edge and military-edge overlays (1366, 1440, 1600, 1680, 1920 and 2560 width variants). The one original-only common-layout file is `gfx/logo2.tgx`.

The shared `chimp*`, `ST*`, animal, unit and building TGX payloads are among the 500 byte-identical common files. No replacement unit/building animation set was found in this HD TGX delta.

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

The Xenia guest log also records `stronghold.mlb=INVALID`: 359 of 1,000 declared records parsed; the parser stopped at entry 359, offset `0x0000DC82`, reason `record_header_seek`. Until the MLB record framing/resource index is understood and tested, the original runtime resource registration order cannot safely be inferred.

## 7. Next engineering gates

1. **Repair and validate `stronghold.mlb` parsing.** Preserve the failing record bytes and derive the exact record-length/header convention from adjacent valid records and independent references. Do not special-case entry 359 or silently truncate the catalog.
2. **Build a resource catalog.** Record each GM1/TGX relative path, SHA-256, GM1 type, record count, entry dimensions, collection/part metadata, TGX dimensions, decoded RGBA hash and provenance. Keep unresolved resource IDs explicitly unresolved.
3. **Decode GM1 collections completely.** Preserve part headers, overlays, offsets and direction metadata. Compare pixel output against the pinned MIT reference decoder; 512-byte ground-diamond decode acceptance alone is insufficient.
4. **Recover MAP-to-resource correspondence.** Use controlled original-editor paired MAP edits and held-out validation. Do not map section 1001/1002/1036/1037 values directly to GM1 records without evidence.
5. **Identify actual gameplay sprite families.** Cross-reference the recovered catalog against `chimp*`, `ST*`, animal, effect and animation TGX resources. Only then select legal, proven replacement art or create contributor-owned redraws/upscales with explicit provenance.
6. **Create a separate runtime format and resolver.** Preserve the original asset tier and fallback; do not alter original MAP/GM1 files to fit an unverified atlas.
7. **Test the actual HD add-on in Xenia, then on physical Freeboot hardware.** Record the exact production XEX hash, add-on hash, SHBE list, frame pacing, memory, visual captures and hardware identity. A static preview cycle is not gameplay acceptance.

**Audit verdict:** V5 is internally checksum-valid and its six DE 4K static images are verified. The inspected Stronghold HD source does not supply new gameplay GM1 TYPE_TILE art or replacement unit/building TGX sprite families. The next useful work is resource-catalog recovery and MAP/GM1 correspondence—not replacing the original game-world art with these splash/map previews.
