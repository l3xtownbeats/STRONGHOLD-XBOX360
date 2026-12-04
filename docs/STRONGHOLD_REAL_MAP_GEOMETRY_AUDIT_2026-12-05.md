# Stronghold 2001 / HD - real MAP geometry and payload audit

**Date:** 2026-12-05  
**Scope:** exact user-supplied Stronghold 2001.rar and Stronghold HD.rar Library files. No Winter Mod assets or derivatives are included.

## Source locks

| Archive | Bytes | SHA-256 | MAP files |
|---|---:|---|---:|
| Stronghold 2001.rar | 91,185,404 | 8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95 | 63 |
| Stronghold HD.rar | 132,672,590 | 6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82 | 179 |

All 63 original MAP payload hashes are present in the HD archive (63/63). The HD archive contains 104 unique MAP payloads.

## Actual PKWARE-DCL verification

Every compressed section in the supplied maps was decompressed. The 12-byte section wrapper's declared uncompressed size, stored size and CRC32 were checked.

| Source | MAPs | Compressed sections | DCL + size + CRC PASS |
|---|---:|---:|---:|
| Stronghold 2001 | 63 | 2,385 | 2,385 |
| Stronghold HD | 179 | 6,860 | 6,860 |
| **Total** | **242** | **9,245** | **9,245** |

No MAP parser failures, DCL failures, output-size mismatches or section CRC mismatches occurred. Raw sections have no inner DCL CRC and are not counted as CRC-verified by this result.

## Section 1050 sizes and centred coordinate window

| MAP size | Original | HD | Centred origin in 400x400 game coordinates | Serialized diamond cells inside window |
|---:|---:|---:|---:|---:|
| 160 | 5 | 7 | 120 | 25,600 |
| 200 | 17 | 39 | 100 | 40,000 |
| 300 | 25 | 63 | 50 | 70,200 |
| 400 | 16 | 70 | 0 | 80,400 |

The map_size x map_size window is a coordinate-space bound, not a dense serialized-array length. The serialized tile domain is an 80,400-cell diamond. A 300x300 centred coordinate window intersects that diamond in 70,200 addressable serialized cells; it does not imply a 90,000-entry section.

This matches the published Sourcehold map-coordinate description: a smaller Stronghold map uses the centre of the common 400x400 game-coordinate space. The runtime conversion keeps origin = (400 - map_size) / 2, then checks the coordinate against the serialized diamond.

Reference: https://github-wiki-see.page/m/sourcehold/sourcehold-maps/wiki/Map-coordinates  
Section 1050 reference: https://github.com/sourcehold/sourcehold-wiki/blob/master/Section-1050.md

## Sparse-layer exceptions - do not invent rules

A read-only profile of decoded sections 1005, 1006 and 1049 was calculated in the centred window and outside it:

- Section 1005 had zero nonzero values outside the centred window in all 242 maps.
- Section 1006 had outside-window nonzero values in a small exception set: one value in mission9.map; the two language/name variants of User Created Map - Coast Castle.map contain 2,510 values each outside the window; the matching mission9.map copy in HD also contains one.
- Section 1049 had one outside-window nonzero value in mission20.map in each source archive.
- Section 1045 is not used as a zero/nonzero boundary sentinel: it contains nonzero default-looking values outside smaller-map windows.

These are observed payload facts, not proof of each layer's semantic meaning. The 1006 values are not converted into walkability or movement rules, and 1049 values are not used as occupancy or placement rules. They remain raw evidence for the next semantic audit. The C corpus probe emits centred-window counts, per-layer outside values, edge counts and bounded examples for the commit-pinned private-source job.

## Runtime consequence

- Keep the documented centred map window for coordinate bounds.
- Keep the 80,400-cell diamond mapping as the only serializer/index authority.
- Do not require every byte in 1006 or 1049 outside the window to be zero.
- Do not infer water, terrain collision, occupancy, ownership or buildability from the histogram.
- The height-only MAP adapter remains partial and fail-closed. The XAM controller remains shadow-only until placement facts, blueprint metadata and original-engine transaction hooks are source-verified.

This is a source-data audit, not a playable-mission, Xenia gameplay, XEX acceptance or physical Xbox 360 test.
