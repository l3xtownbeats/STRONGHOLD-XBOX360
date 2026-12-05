# Stronghold HD gameplay graphics and Russian help audit — 2026-12-05

## GM1 gameplay assets: payload-level audit

The selected Stronghold HD install contains 180 GM1 files. The pass below decodes actual entry payloads, not only GM1 headers.

### Type 3 tile collections

- 20/20 TYPE_TILE GM1 files passed group-table checks.
- 13,264 entries partition into 5,665 ordered image collections.
- Every collection part index, 512-byte RGB555 diamond prefix, entry bound, and TGX RLE overlay stream passed.
- Reconstructed collection geometry totals 10,778,806 atlas pixels across the 20 source files.
- Largest single file's collection allocation is 2,375,520 pixels, below the current per-file decoder cap of 8,388,608 pixels.
- The current native decoder's collection geometry follows the public Sourcehold reference's grouping and atlas-origin rules (entry part/parts, offsetX + horizontalOffset, offsetY). The original source reference is linked below.

The extracted tile_land8.gm1 contains 512 30×16 RGB555 diamond tiles. A visual contact sheet was generated for review, but this image is only a tile sheet, not a map render.

### Non-tile GM1 files

- 152/156 non-tile files decoded all entries successfully: 40,025 entries across interface, animation, font and constant-size categories.
- Four real HD TYPE_MISC1 files use a consistent short payload:
  - tile_chevrons.gm1 — 512 entries, declared height 23, stored height 16
  - tile_cliffs.gm1 — 48 entries at 167→160 rows and one at 23→16
  - tile_rocks_chevrons.gm1 — 64 entries at 25→18 rows
  - tile_walls.gm1 — 63 entries at 186→179, eight at 87→80 and one at 75→68 rows
- Across all 697 entries in these four files, every stored payload is exactly width * (height - 7) * 2; offsets are sequential/tightly packed and the entry sizes sum exactly to the complete data block. No entry relies on bytes from the next image.
- Offline contact sheets decoded from these exact stored rows produce coherent ground/chevron, cliff, rock and wall imagery. This confirms the stored pixel height, not the final draw origin/height.
- The native GM1 decoder now accepts only the exact seven-row-short profile for TYPE_MISC1, decodes height - 7 rows, and preserves the original header value separately as declared_height. Full-height payloads continue to decode at the declared height; all other short sizes are rejected.
- The seven omitted rows are not fabricated as transparent padding. Final runtime placement/anchor semantics remain open pending comparison with the original PC renderer or in-game reference screenshots.

A regression test now covers exact seven-row-short payloads, full-height payloads and rejection of unknown short sizes. A contact-sheet audit bundle is available as Stronghold_HD_MISC1_7row_Audit.zip (SHA-256 7d847644ccf32d1af38203305e0d4917d6aa8d8088e422edce1db78b599243b4).

## Selected HD tile_land8.gm1 quick visual

The preview file Stronghold_HD_tile_land8_512_tiles.png is a two-times enlarged contact sheet of the 512 source RGB555 diamonds. It is a review artifact, not an in-game screenshot.

## Russian Help content staging

The user's help archive was extracted and audited:

- 135 Russian UTF-8 HTML pages, 87,198 Cyrillic characters and 473 relative links; 0 broken relative links.
- 255 image references and 97 unique images; all 97 now resolve in the staged pack. This consists of 94 help PNGs and 3 PNGs decoded from HD TGX fallbacks (Bink256, front_firefly_logo, miles).
- The Russian pages use a small HTML subset: html/head/meta/link/body/br/font(size,color)/center/p/div(class,id)/a(href)/img(src)/h4. They contain no JavaScript. The CSS is a browser stylesheet and cannot be assumed to work in the native XEX.
- The included JunicodeTwoBeta-Medium.ttf has 3,133 cmap entries but is missing all 60 distinct Cyrillic codepoints used by those Russian pages.

### Native font asset prototype

A separate, licensed DejaVu Sans–derived bitmap atlas was generated offline; no TTF font file is included in the package.

- 145 distinct codepoints are covered across Russian Help, the HD sh.tex final catalog and the current MLB translation catalog.
- Both regular and bold 34-pixel faces cover all 145 codepoints.
- Each face is a 1024×512 RGBA8 atlas (2 MiB) with a matching glyph-metrics C header and CSV.
- The atlas is a candidate Xenos text resource only. It is not yet loaded or drawn by the XEX.

The staged help-data package includes 135 HTML pages, 97 resolved PNGs, the referenced stylesheet, the glyph atlas, and SHA-256 manifests. It is a data pack for a future native help viewer, not an integrated help system.

## MAP semantics: deliberate implementation boundary

The public sourcehold/sourcehold-maps project describes sections 1001–1136 and notes that many of its current interpretations are based on Stronghold Crusader maps. Section data types, coordinate packing and tile meanings therefore need validation against actual Stronghold 2001 HD maps before mapping them to GM1 asset indices.

The public Sourcehold game-engine repository is useful for GM1/TGX structure and asset grouping. Its current GameMap::LoadFromDisk/render path is not a replacement for the original game's map simulation; it fills the map with random tiles 0–8. That demo renderer must not be used as the native gameplay map renderer.

References:
- https://github.com/sourcehold/Sourcehold
- https://github.com/sourcehold/Sourcehold/blob/master/src/Parsers/Gm1File.cpp
- https://github.com/sourcehold/sourcehold-maps
- https://github.com/sourcehold/sourcehold-wiki/blob/master/Map-sections-overview.md

## Next required implementation

1. Resolve the TYPE_MISC1 seven-row payload layout with byte-level evidence and reference renders; then add strict regression fixtures.
2. Finish a decoder for every HD GM1 category, compare selected atlases pixel-for-pixel against the PC renderer, and map all parts to object IDs.
3. Decode all TGX resources and validate palettes, transparency and dimension metadata.
4. Parse Stronghold 2001 HD MAP sections, decompress and verify inner payloads, then map serialized tiles to world coordinates and actual GM1 collection IDs.
5. Integrate the 145-glyph atlas and a constrained native HTML/help parser; implement scroll, links/controller focus, text wrapping and image layout.
6. Connect the real map/game simulation, units, buildings, AI, input, audio, saves, and campaigns; test on a physical Xbox 360.

**Acceptance:** this audit advances asset understanding only. It does not prove full asset decode, live MAP rendering, playable gameplay, complete Russian localization, physical-console acceptance, or 1080p/60 FPS.
