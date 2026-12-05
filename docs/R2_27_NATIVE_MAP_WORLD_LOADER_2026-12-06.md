# R2.27 — Native MAP-world layer access (2026-12-06)

## Verified input corpus

The pinned Stronghold HD source archive contains 179 MAP files. An independent structural scan found the expected payload sizes across the corpus: section 1003 = 321,600 bytes (80,400 32-bit values); sections 1005 and 1045 = 80,400 bytes each.

The loader composes the existing bounded container/directory parser and PKWARE-DCL section decoder.

## Implemented

- Added an allocation-free MAP-world loader using caller-owned storage.
- Requires sections 1003, 1005 and 1045, checks the observed decoded lengths, and only publishes the view after successful decompression and CRC validation.
- Keeps the 482,400 bytes of decoded data in caller-owned memory and exposes raw per-index values.
- Added the inverse diamond coordinate mapping and exhaustive 80,400-tile round-trip tests.
- Refactored RTS focus conversion to use the shared coordinate mapper.
- Added strict CI regressions in Fast Track and asset staging; linked the loader into the production XEX source list.
- The primary runtime and Xenia profile retain the decoded world for the XEX lifetime; K2/K3 remain preview-only. On loader failure the preview path remains available.

## Semantic caution

Section 1003 is a confirmed 32-bit stream in the local source corpus. Sections 1005 and 1045 are preserved as raw candidate bytes only. The loader and runtime log do not treat them as height, stair, terrain, or logical-height fields.

The public Sourcehold map-sections documentation tentatively labels 1005 as tile-height data and 1045 as logical terrain height, but also says most of its current knowledge reflects Crusader maps and may differ by game. This is useful research context, not sufficient proof for the original Stronghold 2001 HD data. No placement, terrain, or movement rules have been derived from these candidate bytes.

## Limits

The loader does not infer undocumented terrain/object masks, water/occupancy/enemy-zone semantics, building costs or original engine APIs. Native construction validation still needs rules verified against the selected Stronghold HD binary and its own MAP corpus.
