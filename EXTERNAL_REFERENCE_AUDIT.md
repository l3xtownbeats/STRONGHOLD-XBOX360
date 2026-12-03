# External reference audit — MAP 1036/1037 and GM1 TYPE_TILE

Audit date: 2026-12-03. This is a research/reference record, not a code-import record.
No third-party source code has been copied into this repository.

## Findings

### MAP sections 1036 and 1037

The Sourcehold MAP-sections overview lists both sections as tile data and records:

- **1036:** short tile data; interpreted upstream as terrain roughness data forming patches, with a note that each patch's tile values increment by 64. The terrain-type meaning is explicitly described as mysterious.
- **1037:** byte tile data; described upstream as earth/sand/grass texture data **in Stronghold Crusader (SHC)**.

The same reference lists both sections as present in Stronghold (SH), Crusader (SHC) and Crusader Extreme (SHCE), and the section-size table gives 160,800 bytes for 1036 and 80,400 bytes for 1037. This is consistent with the Xbox-port corpus' typed widths and lengths, but the semantic sentence for 1037 is explicitly SHC-specific. Do not silently transfer the SHC interpretation to Stronghold 1.

Consequences for the model decision:

1. The reference gives independent support for treating 1036 as terrain-related data, potentially patch/roughness-oriented; it does **not** establish that it is a direct GM1 image index.
2. It gives independent support for a texture-related role for 1037 in SHC, but does not state that 1037 is a bitfield. The current observed power-of-two/composite values and T6/T7 remain relevant.
3. Keep M3 (1037 bitfield) as a data-driven hypothesis, not a confirmed semantic verdict. Compare original Stronghold maps and raw section visualizations against the SHC-specific documentation before naming individual bits.
4. The upstream project explicitly warns that most wiki information reflects Crusader maps and may differ in Stronghold. Its C-like structure notes 80,400 usable tiles and distinguishes 100-slot SH from 150-slot SHC directories. This reinforces the need for target-version validation.

### GM1 TYPE_TILE payload — decisive external description

The MIT-licensed Gm1KonverterCrossPlatform repository documents TYPE_TILE building parts as:

- A 30×16 ground diamond at the start of each part.
- The diamond is stored as 512 bytes (256 RGB555 pixels).
- An optional RLE-encoded image follows the 512-byte diamond and is drawn above it.
- RLE tokens encode literal pixels, transparent runs, repeated pixels and scanline breaks.

Its implementation independently confirms the payload interpretation:
- `TileObjectCodec.DiamondByteSize = 512`.
- `DrawImageOnTop` starts reading at byte position 512.
- The overlay parser handles token types 0 (literal), 1 (transparent), 2 (repeated pixel) and 4 (newline).
- The same renderer draws the diamond separately from the overlay.

This resolves the former ambiguity around `bytes_after_512`: for TYPE_TILE records, these bytes are not evidence of a separate embedded TGX file. They are consistent with the optional RLE overlay stream. The exact byte counts (120–236 in the inspected tile_land8 corpus) are payload lengths, not a fixed 448-byte tail. Do not append 448 bytes or assume a 960-byte stored record.

The 960-byte rectangle is only the uncompressed 30×16 rectangular RGB555 canvas. The 512-byte diamond is the non-rectangular ground mask; the remaining rectangular pixels are not stored as a fixed padding block.

## License and provenance gate

| Reference | Declared license | Use in this project |
|---|---|---|
| sourcehold/Sourcehold | MIT | Stronghold 1 implementation/format reference. Any future code reuse requires MIT copyright and license notice retention. |
| sourcehold/sourcehold-maps | GPL-3.0 | Independent MAP format documentation, map previews and section imaging only for now. No code copied. Do not transplant its library into this XEX project without an explicit GPL compatibility decision. |
| sourcehold/OpenSHC | GPL-3.0 | Crusader 1.41 reference only. No code copied; version-specific semantics must not be treated as Stronghold 1 facts. |
| PodeCaradox/Gm1KonverterCrossPlatform | MIT | Independent GM1/TGX decoder oracle and format reference. No code copied. If code is ever reused, retain MIT notice and record exact upstream revision/files. |

The repositories' licenses were checked in their LICENSE files / GitHub repository metadata on the audit date. Proprietary game assets remain excluded; only user-owned legal assets may be used.

## Reproducible reference locations

- sourcehold-maps MAP overview: https://github.com/sourcehold/sourcehold-maps/wiki/Map-sections-overview
- sourcehold-maps section sizes: https://github.com/sourcehold/sourcehold-maps/wiki/Section-sizes
- sourcehold-maps machine-readable structure notes: `structure/README.md`, `structure/map_structure.h`
- Sourcehold Stronghold 1 implementation: https://github.com/sourcehold/Sourcehold
- OpenSHC Crusader 1.41 reimplementation: https://github.com/sourcehold/OpenSHC
- GM1/TGX converter: https://github.com/PodeCaradox/Gm1KonverterCrossPlatform
- TYPE_TILE implementation oracle: `Gm1KonverterCrossPlatform.Core/Codecs/TileObjectCodec.cs`
- TGX RLE oracle: `Gm1KonverterCrossPlatform.Core/Codecs/TgxCodec.cs`
- GM1 container layout oracle: `Gm1KonverterCrossPlatform.Core/Files/Gm1File.cs`

## Required next validation

1. Preserve current 1036/1037 raw metrics and T1/T2/T6/T7/T8 results as the Xbox-port corpus baseline.
2. Add a target-version comparison table: Sourcehold description, Stronghold 1 observations, Crusader-only notes, confidence, unresolved points.
3. Use sourcehold-maps' section imaging / preview as a separate visual reference for each of the 63 Stronghold 1 maps. Record mismatches; do not modify the MAP parser.
4. Run the external TYPE_TILE decoder on a legally supplied copy of `tile_land8.gm1`, then compare exported part overlays pixel-for-pixel with a host decoder built from this repository's parser. The comparison must preserve the 512-byte diamond and decode the RLE bytes after it as a separate overlay.
5. The current `stronghold_gm1_decode_tiles()` intentionally returns only the 512-byte ground diamonds. A later renderer needs an explicit overlay decode/composition path; do not silently treat the tail as another standalone TGX file.
6. Only after differential tests pass should the overlay be integrated into G4/G6 rendering.

## Status

- MAP reference review: complete as literature review; target-version semantic verification remains open.
- 1036/1037 model: **not closed**. Upstream documentation strengthens the terrain-related interpretation but does not resolve M3a vs M3b or establish per-bit meanings.
- TYPE_TILE tail interpretation: external format evidence found; local differential pixel test still pending.
- Third-party code import: none.

### Serialized tile geometry cross-check

The project's `xbox360/map_tiles.c` was read directly. It does not describe a rectangular 400×201, 402×200 or 600×134 grid. It maps the serialized indices into a diamond lattice:

- 200 ascending rows of lengths 2, 4, …, 400;
- 200 descending rows of lengths 400, 398, …, 2;
- screen coordinates span 0..400 on both axes;
- the two neighbor offsets used by the diagnostic are exactly `(x+1,y+1)` and `(x+1,y-1)`.

An independent enumeration of the exact `map_tiles.c` mapping gives 80,000 valid pairs for the first offset and 80,000 for the second, 160,000 total per map. This explains the previously puzzling 160,000 count: it is the sum of two directed diagonal-neighbor scans over the diamond lattice, not the rectangular-grid formula `2wh-w-h`. The sourcehold-maps wiki independently describes the 80,400 usable positions as four triangles of 20,100 tiles each. The actual map_tiles.c mapping, not a rectangle candidate, is the authoritative geometry for T7/T8 adjacency.
