# R2.27 — Native MAP-world layer access (2026-12-06)

## Verified input corpus

The pinned Stronghold HD source archive contains 179 MAP files. An independent structural scan found the expected payload sizes across the corpus: section 1003 = 321,600 bytes (80,400 little-endian 32-bit values); sections 1005 and 1045 = 80,400 bytes each.

## Implemented

- Added an allocation-free MAP-world loader which composes the existing bounded container/directory parser and PKWARE-DCL section decoder.
- Requires sections 1003/1005/1045, checks exact decoded sizes, and only publishes the view after successful decode and CRC validation.
- Stores the 482,400 bytes of decoded layers in caller-owned memory and exposes tile reads by serialized index or game-space coordinates.
- Added the inverse diamond coordinate mapping and exhaustive 80,400-tile round-trip assertions.
- Refactored RTS focus conversion to use the shared coordinate mapper.
- Added strict CI regressions to Fast Track and asset staging; linked the loader into the production XEX source list.

## Acceptance boundary

The three section values remain raw codes. This layer does not infer undocumented terrain/object masks, water/occupancy/enemy-zone semantics or building costs. Native construction validation still needs authoritative game rules from the executable/data. This is a real MAP data access path, not yet the full game simulation.
