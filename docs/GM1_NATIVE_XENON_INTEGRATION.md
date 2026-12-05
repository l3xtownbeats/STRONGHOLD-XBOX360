# GM1 native parser integration — 2026-12-05

## Runtime integration

The production Xenon title now compiles both `gm1_decode.c` and `tgx_decode.c`. This activates the bounded C17 GM1 parsing/decoding implementation in the native executable instead of leaving it as an unlinked host-side module.

The implementation follows the verified GM1 record layout in the pinned MIT Sourcehold reference:
- upstream: `sourcehold/Sourcehold`
- commit: `779cc325103148eb85f1ae16790c196d50d5059e`
- source file: `src/Parsers/Gm1File.cpp`

The parser reads the 88-byte fixed header, 10×256-entry RGB palette, per-entry offset and size tables, 16-byte image headers, then the compressed data block. All multibyte values are read explicitly as little-endian, suitable for Xenon's PowerPC big-endian CPU. File ranges, entry counts, image dimensions, output budgets, and tile collection partitions are bounded before allocation or decode.

## Supported paths in the native module

- Types 1, 4 and 6: TGX-backed interface/font/constant-size images.
- Type 2: palette-indexed TGX animation, selecting the image's palette bank.
- Types 5 and 7: uncompressed 16-bit image paths, including the seven omitted transparent rows in type 5 and ARGB1555 alpha in type 7.
- Type 3: 30×16 diamond tile extraction and reconstruction of multipart building/decoration collections, including horizontal offsets.

The decoder exposes entry metadata, single-image decode, tile extraction and multipart tile-collection reconstruction APIs.

## Regression coverage

CI now compiles and runs three native C fixtures:
1. TGX palette/RLE fixture.
2. GM1 multipart collection reconstruction and horizontal-offset/bounds fixture.
3. GM1 type-5 transparent-row and type-7 ARGB1555 alpha fixture.

The Xenon build workflow runs the same decoder fixtures before the expensive cross-toolchain stage.

## Remaining integration boundary

Linking the parser into the XEX and validating its host-side decoding is not the same as loading every original GM1 file in the title. The current main title still uses the host-baked SHBE atlas for its diagnostic display. Runtime file enumeration, GM1 asset registry/manifest lookup, cache lifecycle, Xenos texture upload of decoded collections, and mapping MAP terrain indices to the correct GM1 tile collection still need to be wired and tested against the user's complete original Stronghold 1 data directory.

No claim is made here that the campaign renderer, buildings, units, economy, AI, menus, save/load, sound, or complete game loop are finished.
