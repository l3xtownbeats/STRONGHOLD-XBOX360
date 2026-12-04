# Phase 3 terrain research: MAP sections and GM1 tile collections

Research date: 2026-12-03
Branch: `main`
Base audit revision: `05bfe2b6ec4074ac33cc3adf6d48b9f5a32c4f1d`
Scope: format research and diagnostics only. The MAP parser and runtime renderer are not changed by this note.

## Gate status

- G1 (host tests, 63-map audit, XEX2 build): passed on `05bfe2b6`.
- U4 variants: 0/4/8/12 bytes, distribution 1/1/6/55 over 63 MAPs.
- G2 (semantic relationship between MAP section 1001 and `tile_land8.gm1`): direct-index hypothesis rejected; packed/cache interpretation remains to be verified against original Stronghold 1 rendering.
- G3 (MAP-driven terrain renderer): not started. The existing 40x40 GM1 demo remains synthetic and is not a map renderer.
- Hardware acceptance: no UART log, console screenshot, physical-console run, Xenia runtime log, or 30-minute test has been supplied.

## 1. What the 1001 range audit proves

The InstallShield inspection job decoded `tile_land8.gm1` as 512 tile entries and inspected section 1001 on all 63 extracted MAP files. Each section 1001 contains 80,400 little-endian 16-bit values.

Aggregate results:

| Measurement | Result |
|---|---:|
| Maps inspected | 63 |
| Values inspected | 5,060,400 |
| Minimum | 0 |
| Maximum | 65,535 |
| Values below 512 | 3,287,290 |
| Values 512 or greater | 1,777,910 |

A section-1001 value is therefore **not** a direct index into a 512-entry GM1 array. Masking to 9 bits or clamping values would silently corrupt the data. The range test does not rule out a packed 16-bit value containing an index subfield; it only rules out treating the whole value as the index.

## 2. Alternative interpretation of section 1001

The Sourcehold map-section overview describes section 1001 as containing many non-unit objects and tentatively identifies it as a screen-drawing cache. Its dedicated note reports that wiping the section removes buildings, towers and floor texture until the game refreshes/redraws them. This is useful reverse-engineering evidence, but the Sourcehold map documentation explicitly notes that much of its interpretation is based on Crusader data. It is not, by itself, final proof for the original Stronghold 1 MAP variant used here.

Working conclusion: section 1001 should be treated as a draw/cache layer, not as the authoritative ground-terrain index array, until an original-Stronghold-specific render comparison proves otherwise.

Relevant references:

- [Sourcehold map-section overview](https://github.com/sourcehold/sourcehold-wiki/blob/master/Map-sections-overview.md)
- [Sourcehold section 1001 observations](https://github.com/sourcehold/sourcehold-wiki/blob/master/Section-1001.md)

## 3. Other MAP sections to investigate

The same overview describes the following candidate layers:

| Section | Documented interpretation | Use in this project |
|---:|---|---|
| 1002 | 16-bit tile data; terrain-related metadata including keeps, stockpile, boulders and iron | Inspect values and original-game behavior; do not assume it directly selects ground textures |
| 1003 | 32-bit tile data; building and non-buildable terrain flags such as water, rocks and hills | Object/terrain classification candidate |
| 1004 | 16-bit tree and rock identifiers | Object lookup candidate |
| 1005 | 8-bit height and stair data | Elevation candidate |
| 1006 | 8-bit movement-direction flags | Navigation, not ground art |
| 1008 | 16-bit random values used for texture variation | Likely variation input, not a tile ID |
| 1036 | Present in all 63 original Stronghold maps; 16-bit, 80,400 values/map, range 0..62,416 | Numeric layer confirmed; semantic meaning still unverified |
| 1037 | Present in all 63 original Stronghold maps; 8-bit, 80,400 values/map, 21 distinct values | Numeric layer confirmed; do not assume Crusader texture-flag semantics without original-title evidence |
| 1045 | Present in all 63 original Stronghold maps; 8-bit, 80,400 values/map, 160 distinct values | Additional byte-wide layer; semantic meaning unverified |

References:

- [Sourcehold map-section overview](https://github.com/sourcehold/sourcehold-wiki/blob/master/Map-sections-overview.md)
- [Section 1036 observations](https://github.com/sourcehold/sourcehold-wiki/blob/master/Section-1036.md)
- [Section 1037 texture flags](https://github.com/sourcehold/sourcehold-wiki/blob/master/Section-1037.md)

The REV.82 MAP inventory now confirms sections 1036, 1037 and 1045 are present in all 63 original Stronghold 1 maps. Their exact widths, ranges, unique-value counts and CRC results are recorded in `docs/data/STRONGHOLD1_MAP_SECTION_INVENTORY_REV82.json`. This confirms structural presence only; their cross-title semantics remain unproven. No MAP parser validation is changed.

## 4. GM1 TYPE_TILE structure: missing part-image path

The GM1 format notes describe each TYPE_TILE entry as a diamond tile plus a normal TGX-compressed image part. The 16-byte image header contains dimensions, image offsets, part index/count, tile vertical offset, direction, horizontal offset, part width and color.

The Sourcehold implementation independently confirms the collection model:

1. Entries with `part == 0` begin collections.
2. The collection's part count is taken from the first entry's `parts` field.
3. Each part's `offsetX`, `offsetY`, `width` and `height` contribute to the combined collection bounds.
4. Per-part offsets and `tileOffsetY` place the image relative to the collection.
5. The first 512 bytes hold the 30x16 diamond tile pixels.
6. The bytes after offset 512 are decoded as a TGX image part and placed into the collection atlas.

The Xbox 360 decoder now has two separate paths: `stronghold_gm1_decode_tiles()` extracts the 30x16 diamond pixels, while `stronghold_gm1_decode_tile_collections()` validates ordered `part`/`parts` groups and reconstructs each collection's TGX parts into a bounded RGBA atlas. The collection path applies Sourcehold's `offsetX + horizOffset` / `offsetY` placement, clips writes to the validated atlas rectangle, and caps aggregate atlas storage at 8 Mi pixels. Host fixtures cover a two-part atlas and malformed part ordering. This validates the parser/compositor contract, not all production GM1 collection variants or which MAP field selects a collection.

References:

- [Sourcehold GM1 format notes](https://github-wiki-see.page/m/sourcehold/Sourcehold/wiki/Gm1-file)
- [Sourcehold GM1 parser](https://github.com/sourcehold/Sourcehold/blob/master/src/Parsers/Gm1File.cpp)
- [Sourcehold TGX parser](https://github.com/sourcehold/Sourcehold/blob/master/src/Parsers/TgxFile.cpp)

## 5. Coordinate and renderer constraints

`map_tiles.c` provides the serialized-index to triangular-row and screen-tile coordinate conversion. Keep this layer independent of semantic MAP decoding. A renderer should consume a validated, explicit per-tile draw record; it should not derive semantic IDs by truncating arbitrary section values.

The next renderer work must therefore be split into two separate decoders:

- ground classification/variation from the original-Stronghold MAP layers, once their roles are verified;
- GM1 collection metadata and TGX part assembly, for collection-level images and overlays.

Only after both paths are independently validated should a host rasterizer generate a ground-map image for comparison with a trusted original-game screenshot. The embedded MAP preview is useful as a broad comparison, but is not a substitute for an in-game screenshot because it may be a separate authored image.

## 6. Next diagnostic step

Continue by reverse-engineering the 1014 and 1091 variable-length structures, then correlate the independently measured 1002-1008, 1033, 1036, 1037 and 1045 value distributions against the original executable and trusted in-game captures. Structural presence and histograms are now available; semantic meaning and renderer composition are still open.

Do not change the closed MAP parser, do not implement a guessed 1001 bit mask, and do not call the synthetic GM1 grid a real terrain renderer.

Every code change in this phase must be followed by the full 63-MAP inspection, strict host tests, XEX2 build and SHA-256 capture.


## REV.33 — R23 FULL ARSENAL (normative)

Every research or implementation task must exhaust the applicable evidence channels before it is called blocked:
- **C1 / primary sources:** open the relevant published source files and pin the upstream revision; cite the exact schema or algorithm beside conclusions. For this phase, Sourcehold MAP preview layout is checked against `structure/construct/construct_map_brief.py` and `sourcehold/maps/Preview.py`; the former specifies preview size/raw/compressed/CRC/data fields, and the latter specifies a 512-byte palette followed by a 200×200 indexed image.
- **C2 / executable oracle:** build and run the pinned MIT GM1 Core/test solution; do not treat source inspection alone as a render comparison.
- **C3 / numeric evidence:** compute per-map preview hashes, palette/image dimensions, uniqueness, entropy and directional-gradient statistics; compute terrain-height histograms from original MAP data.
- **C4 / robustness:** retain strict parser tests and add fuzz/property tests for every new parser boundary. A failed upstream checkout/build or missing source asset is a recorded attempt, not a PASS.
- Visual inspection is secondary to numeric comparison. No preview similarity conclusion is accepted without machine-readable per-map statistics.
- Arithmetic summaries must be generated and cross-checked by executable scripts.

### B10 — C1 preview scan
The native container header places the preview block at byte 8; the 12-byte preview subheader is followed by compressed payload at byte 20; the description begins at byte `8 + preview_size`. The pinned Sourcehold Construct schema defines the same fields. Sourcehold's `Preview.get_image()` defines a 512-byte palette and a square indexed image whose current implementation expects 200×200. CI now runs the independent Sourcehold parser over the full original MAP corpus, checks decoded length/CRC/dimensions, and writes per-map hashes and image statistics. This does not claim the preview is a rendered terrain map; it is an authored preview artifact.

### B11 — C2 renderer oracle
CI clones and tests the pinned MIT `Gm1KonverterCrossPlatform` Core solution at `8402c8ddd232739052ef1de059a031a7b59fdc90`. This is a build/test integration step, not yet an assertion that the reference renderer's complete collection output matches the Xbox implementation; that requires a shared golden corpus and byte/pixel comparator.

### B12 — C3 height invariants
The 63-map inspector now emits full per-map histograms for section 1037 and candidate section 1045, while existing section 1005 u8 statistics remain available. No discontinuity threshold is hard-coded. A threshold proposal must be derived from corpus histograms, state its population and quantile rule, and be validated against independent maps before it can become a renderer invariant.


## REV.82 — Original Stronghold MAP section inventory

On 2026-12-04 the pinned original installation was re-extracted and all 63 MAP files were scanned with the current project parser/decompressor. Sections 1001-1008, 1014, 1033, 1036, 1037 and 1045 are present in every map. Section 1027 is present in two maps; sections 1084-1095 appear in varying subsets. Twenty-five selected section IDs were decoded with valid CRCs. See [the full REV.82 section inventory](../docs/STRONGHOLD1_MAP_SECTION_INVENTORY_REV82.md) and [machine-readable data](../docs/data/STRONGHOLD1_MAP_SECTION_INVENTORY_REV82.json).

The 1014 payload is 312,000 uncompressed bytes in every map. Although that equals 4,000 × 78, no 78-byte record structure is claimed until field boundaries and cross-map behavior are validated. Section 1091 is a large variable-size compressed structure (288,932, 289,532 or 293,136 uncompressed bytes); section 1027 is a 289,332-byte uncompressed optional section in two maps. These are the next record-level research targets.
