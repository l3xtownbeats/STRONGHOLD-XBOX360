# Stronghold MAP format notes for the Xbox 360 port

Status: reverse-engineering notes, 2026-12-03. This document separates confirmed structures from assumptions. It is not a claim that the campaign map loader is implemented.

## Confirmed file layout

The original Stronghold `.map` container is a sequence of structured blocks, not a flat bitmap.

1. The file begins with a little-endian DWORD magic value `0xFFFFFFFF`.
2. The following DWORD is the preview block's uncompressed size.
3. The preview block has a 12-byte section header: uncompressed size, compressed size, CRC-32.
4. The preview payload is PKWARE DCL / blast-compressed. Its uncompressed data is a 512-byte RGB555 palette followed by an indexed square image. The existing `map_decode.c` handles this first block and reports CRC mismatches without discarding otherwise valid preview pixels.
5. The custom description follows the preview. Its header contains five DWORDs: total description structure size, string-table flag, string-table index, uncompressed size, compressed size, and CRC-32 (the serialized structure is 24 bytes including the data-size fields). The text data is compressed.
6. A map directory follows the description and several small/partly undocumented header structures. The directory describes the map's data sections and their offsets.

The preview decoder in `map_decode.c` intentionally stops after the first block. It does not yet parse the description, directory, or gameplay sections.

## Directory structure (Sourcehold map research)

The independently reverse-engineered `sourcehold/sourcehold-maps` implementation describes the directory as:

- DWORD `directory_size`
- DWORD `size` (aggregate section-data size)
- DWORD `sections_count`
- five DWORD directory metadata values
- arrays of DWORDs for uncompressed section lengths, stored section lengths, section IDs, compression flags, and section offsets
- final DWORD metadata value

Two directory variants are documented: 100 slots (2036 bytes) and 150 slots (3036 bytes). The 100/150-slot choice depends on directory metadata; do not infer it from the preview dimensions. A directory entry's compression flag is 1 for PKWARE-compressed data. Offsets are relative to the beginning of the section-data region.

These sizes and field ordering are useful for implementing a bounded parser, but the Xbox port must validate them against the actual Stronghold map files shipped in this repository before trusting any offsets.

## Gameplay section facts

The reverse-engineered section catalogue identifies, among others:

| Section | Known interpretation | Data representation |
|---|---|---|
| 1001 | Render/cache-related tile objects | compressed 16-bit tile data |
| 1002 | Terrain-related data (including keep/stockpile/boulder/iron values) | compressed 16-bit tile data |
| 1003 | Building and non-buildable terrain information | compressed 32-bit tile data |
| 1004 | Tree/rock identifiers | compressed 16-bit tile data |
| 1005 | Terrain height and stairs | compressed 8-bit tile data |
| 1006 | Tile movement-direction flags | compressed 8-bit tile data |
| 1008 | Texture variation/random values | uncompressed 16-bit tile data |

The map world is represented by a diamond/triangular serialized tile system. The Sourcehold map tooling documents 80,400 serialized tile values for the standard world tile grid. The Xbox port must preserve the exact row/edge ordering when mapping serialized tile indices to the 2D world grid.

## Implementation plan

1. Add a bounds-checked description reader and directory parser. Validate directory sizes, slot counts, section count, offsets, lengths, and compression flags before exposing any section.
2. Add a section accessor that decompresses a selected section into caller-owned memory with a strict output cap and CRC reporting.
3. Decode section 1002/1003/1005/1008 into typed tile arrays and verify expected element counts on real bundled maps.
4. Implement serialized-tile-to-world-coordinate conversion and render a real map using the existing `tile_land8.gm1` tile set. Keep the existing preview path as a fallback.
5. Only after terrain and height are validated, add buildings, trees, rocks, units, and gameplay state.

## References

- Sourcehold map-format reverse engineering: https://github.com/sourcehold/sourcehold-maps
- Sourcehold map-file overview: https://github-wiki-see.page/m/sourcehold/Sourcehold/wiki/Map-file
- Sourcehold map-section overview: https://github.com/sourcehold/sourcehold-wiki/blob/master/Map-sections-overview.md

## Important limitations

- The Sourcehold map catalogue contains some Stronghold Crusader-specific sections and sizes. Each section must be checked against original Stronghold 1 files before use.
- The existing random 40x40 GM1 terrain demo is a renderer test only. It is not loaded from a campaign map and must not be described as real gameplay.
- No changes to original map files are made by this porting work.


## Header structures before the section directory (refined)

The Sourcehold serializer gives the following order after the preview block:

1. Description: six little-endian DWORDs — `size`, `use_string_table`, `string_table_index`, `uncompressed_size`, `compressed_size`, `crc32` — followed by `compressed_size` bytes. Its outer serialized length is `24 + compressed_size`; the stored `size` field is `20 + compressed_size`.
2. U1: DWORD payload length, then that many bytes. Known payload begins with two DWORDs.
3. U2: DWORD payload length, then bytes. Known fields include map type, a 20-byte middle field, and player count.
4. U3: DWORD payload length, then bytes. Known leading DWORDs include two values and a map-locked flag.
5. U4: DWORD payload length, then bytes. Known leading DWORDs include three values and an unbalanced flag.
6. Four reserved bytes (`ud`).
7. Directory header and section payload region.

Each U-block must be skipped using its own length prefix, not a hard-coded offset. Every addition and offset calculation in the C parser must use checked arithmetic before pointer advancement.

The directory's five metadata DWORDs are `directory_u1[5]`; the first value selects 100 slots when below 161 and 150 slots when at least 161 in the Sourcehold implementation. The directory byte sizes are therefore 2036 and 3036 respectively. Its five parallel arrays are ordered: uncompressed lengths, stored lengths, section IDs, compression flags, and offsets. A final DWORD follows those arrays.

**Porting caveat:** the Sourcehold implementation and much of its section catalogue are based on Stronghold Crusader research. These field layouts are a parser reference, not proof that every original Stronghold 1 map uses identical values. The native implementation must validate the directory against several real Stronghold 1 maps and reject inconsistent sizes/counts/overlapping ranges instead of attempting recovery by guessing.


## Serialized tile-grid addressing

The Sourcehold tile-system decoder reads the typed section stream as 400 serialized rows: row lengths are `2, 4, 6, …, 400`, then mirrored as `400, 398, …, 2`. The total is 80,400 values. Every row includes its two edge/header values in the serialized stream; do not strip them before calculating indexes.

The Xbox port now has `map_tiles.c/.h` with a bounded 80,400-value layer view for 1-, 2- and 4-byte little-endian elements. Index-to-row lookup uses binary search; row/column and screen-tile coordinates are returned without floating-point operations. The screen-tile lattice spans coordinates 0–400.

Current XEX diagnostics attempt sections 1002 (2-byte values), 1003 (4-byte values), 1005 (1-byte values) and 1008 (2-byte values). A layer is accepted by the tile-grid view only when its decoded byte count is exactly `80400 * element_width`.

**Caveat:** the row and coordinate interpretation follows the reverse-engineered Sourcehold implementation. It must still be checked against original Stronghold 1 MAP files before the mapping is used to paint the final game world. The present code validates and samples layers; it does not yet draw actual MAP terrain.


## Additional typed-layer probes — 2026-12-03

The native MAP diagnostic now probes sections 1001 (16-bit render/cache tile data), 1004 (16-bit tree/rock IDs) and 1006 (8-bit movement-direction flags), in addition to 1002, 1003, 1005 and 1008. Sourcehold declares section 1001 as an unsigned 16-bit tile section, so the loader validates it as an 80,400-entry stream.

The section interpretations and element widths are based on the Sourcehold reverse-engineering catalogue. They remain provisional for Stronghold 1 until exercised against the original game's MAP files. The loader only accepts a typed tile layer if the decoded size exactly matches 80,400 values at the specified width.

## Bidirectional serialized-tile addressing — 2026-12-05

`map_tiles.c/.h` now expose both directions of the serialized coordinate mapping:

- `stronghold_map_tile_position(index, &position)` resolves a serialized entry to its `(tile_x, tile_y)` address.
- `stronghold_map_tile_index_from_position(tile_x, tile_y, &index)` performs the exact inverse and rejects coordinates in the triangular-grid holes.

For upper rows (`tile_x < 200`), the row begins at `tile_y = 199 - tile_x`, has `2 * (tile_x + 1)` entries, and its serialized base is `tile_x * (tile_x + 1)`. For lower rows, the implementation mirrors the row from the end of the serialized stream. Arithmetic is integer-only and bounded to the 400×400 coordinate square.

The host regression exhaustively checks all 80,400 serialized indices, round-trips every valid address, enumerates all 160,000 possible `(tile_x, tile_y)` pairs, and verifies that exactly 80,400 are accepted. Invalid coordinates return false and zero the output index.

**Scope boundary:** this is an address-conversion primitive only. It does not interpret MAP section values as terrain, occupancy, building IDs, water, slope, ownership, or path passability. The coordinate equations still derive from Sourcehold's documented tile ordering and remain subject to the original Stronghold 1 MAP validation caveat above. No placement or economy behavior is inferred.
