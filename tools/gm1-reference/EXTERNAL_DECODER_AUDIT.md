# GM1/TGX external decoder audit

Audit date: 2026-12-04  
Scope: reference-only inspection; no external decoder code copied into the Xbox 360 runtime.

## Primary differential oracle

- Repository: https://github.com/PodeCaradox/Gm1KonverterCrossPlatform
- Immutable revision: `8402c8ddd232739052ef1de059a031a7b59fdc90`
- License: MIT (LICENSE file inspected at the pinned revision).
- Relevant files:
  - `Gm1KonverterCrossPlatform.Core/Codecs/TgxCodec.cs`
  - `Gm1KonverterCrossPlatform.Core/Files/Gm1File.cs`
  - `Gm1KonverterCrossPlatform.Core/Files/TgxFile.cs`
  - `Gm1KonverterCrossPlatform.Core/Files/TgxImageHeader.cs`
  - `Gm1KonverterCrossPlatform.Core/Codecs/TileObjectCodec.cs`
  - `Gm1KonverterCrossPlatform.Core/Imaging/Argb1555.cs`
- The existing `tools/gm1-reference` exporter already checks out this exact commit and uses its tile-object renderer as the G3 reference. Export metadata now records repository, immutable revision, and license alongside the input GM1 SHA-256.

### Confirmed format semantics in the pinned source

- TGX standalone header: 2 little-endian u32 values (width, height), then RLE payload.
- RLE token: high 3 bits select token class; low 5 bits encode length minus one.
- Token classes: 000 literal stream, 001 transparent run, 010 repeated color, 100 row/newline.
- Literal non-palette colors are little-endian u16 ARGB1555; the reference decoder forces bit 15 for stored literal colors. Transparency is represented by transparent-run tokens.
- Palette-indexed animation data consumes one byte per literal/repeated color and looks up the selected color-table entry.
- GM1: 88-byte header, 10 x 256-entry u16 palette banks, per-image offset/size tables, 16-byte image headers, then data.
- GM1 tile/building objects may comprise multiple image parts; the reference renderer groups and composes those parts. A flat per-record comparison is not a substitute for object composition.

## Secondary decoder candidate

- Repository: https://github.com/LordVonAdel/stronghold-gm1
- Immutable revision: `fd1b3225fdd7a46693d9f0bbec7c27ec5957f533`
- Package-declared license: ISC (`package.json`); no standalone LICENSE file was present at the inspected revision.
- Relevant files: `GM1.js`, `TGX.js`, `utils.js`.
- Status: inspected as a secondary reference only; not vendored and not used by CI/runtime.

Observed limitations that prevent treating it as an acceptance oracle:
- TGX header dimensions are read as u16 at offsets 0 and 4, unlike the u32 standalone header in the primary reference.
- GM1 source comments explicitly say tile sets, uncompressed images, and type 0x07 are not tested.
- GM1 type 3 tile handling has incomplete/dead code paths; `readTile` returns the overlay before a later composition return.
- Package test command is a placeholder that exits with failure.
- No standalone license file; package metadata declares ISC. Preserve attribution and license metadata if any code is ever reused.

## Other references

- RTS Museum Stronghold format notes: https://www.rtsmuseum.com/docs/en/stronghold-formats
  - Useful as a format cross-check and for describing unit animation/palette semantics.
  - Its own notes identify its Python GM1/TGX decoder as a port of the primary MIT project, so it is not an independent decoder implementation.
- Sourcehold issue #73: https://github.com/sourcehold/Sourcehold/issues/73
  - Identifies Stronghold Image Toolbox and Firefly Crusader modding utilities as historical tools. The linked binary downloads are not used in CI or port runtime.
- Community TGX discussion: https://www.reddit.com/r/stronghold/comments/st5csk
  - Reports a conversion/import pitfall; treated as anecdotal workflow guidance, not a format specification.

## Differential-test policy

1. Primary G3 oracle remains the pinned MIT renderer at the immutable revision above.
2. Secondary decoder may be used for diagnostics only after its output is normalized to the same ARGB1555/RGBA convention.
3. No PASS is inferred from source inspection. A real differential PASS requires the same legal input GM1/TGX file, recorded SHA-256, full decoded pixel comparison, and archived report.
4. No proprietary game asset is committed. Inputs remain private/cached and must be SHA-256-verified before bake.
5. External code is not copied into the Xenon runtime. Any future code reuse requires an explicit source/license record and target-compatible implementation review.
