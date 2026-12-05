# Stronghold — mission0 MAP 1002 → GM1 metadata validation

**Audit date:** 2026-12-05  
**Status:** PASS — section integrity and record metadata only  
**Branch:** `integration/gamepad-native-v6`

## Input and section integrity

| Field | Verified value |
|---|---:|
| MAP file | `mission0.map` |
| File size | 713,666 bytes |
| MAP SHA-256 | `ab7fe991204080f7c24dd6188fe8f59f08e7f208e458ef0c84902c65c62674d4` |
| Section | `1002` |
| Decoded size | 160,800 bytes |
| Decoded type | 80,400 little-endian `uint16` values |
| Inner CRC-32 | `ad527c33` — PASS |
| Unique global GM1 record IDs | 553 |
| Min / max global ID | 0 / 6421 |
| Unmapped cells | **0 / 80,400** |

Every section-1002 value in this MAP resolved to one of the six executable-registry-backed GM1 record ranges. The six corresponding GM1 files were independently parsed; every local referenced record exists and its type/header/multipart membership was validated.

## Per-resource usage in mission0.map

| GM1 resource | Type | MAP cells | Unique referenced records | Referenced collections | Nonzero multipart parts |
|---|---:|---:|---:|---:|---:|
| `tile_land8.gm1` | 3 | 60,996 | 2 | 2 | 0 |
| `tile_chevrons.gm1` | 5 | 3,209 | 239 | 239 | 0 |
| `tile_sea8.gm1` | 3 | 12,762 | 281 | 208 | 73 |
| `tile_goods.gm1` | 3 | 3,433 | 31 | 8 | 23 |

The referenced resource cells sum to 80,400. `tile_cliffs.gm1` and `tile_land3.gm1` are part of the six-resource registry but have no references in this particular MAP.

## Verified GM1 file identities

| File | Type | Records | Collections / direct-image bank | Bytes | SHA-256 |
|---|---:|---:|---:|---:|---|
| `tile_land8.gm1` | 3 | 512 | 512 | 366,384 | `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7` |
| `tile_chevrons.gm1` | 5 | 512 | 0 | 509,016 | `3922f7240d20eabf79153563d92275a191595841d2ab204a6cb3926c5dab113a` |
| `tile_sea8.gm1` | 3 | 1,060 | 880 | 662,276 | `383689979c4b3cdb036d6370a0c900257a83047e47df8ea71022fb53f3cc6dad` |
| `tile_cliffs.gm1` | 5 | 49 | 0 | 468,144 | `0da3756a637e6c032648d241e0712204529d8014559116745aab94fbe0f7d63a` |
| `tile_land3.gm1` | 3 | 315 | 315 | 334,244 | `a35f3385045ff20af9e2cd9ecc9a0477e085bb45c4c8109051bbeb5e186a969d` |
| `tile_goods.gm1` | 3 | 1,032 | 258 | 1,053,252 | `098e1a60834da0d6aa8e838009f67d94fde73bc38a587cea67bb2e7d8f0bc4b7` |

## Engineering consequences

- Type 3 resources (`tile_land8`, `tile_sea8`, `tile_land3`, `tile_goods`) carry diamond/tile data plus multipart TGX collections. The renderer must use collection boundaries, part ordering, atlas origins, and part offsets; a referenced record cannot be flattened to a collection ordinal.
- Type 5 resources (`tile_chevrons`, `tile_cliffs`) are direct ARGB1555 images with seven omitted transparent rows. They use the image path, not the type-3 collection decoder.
- The native `map_gm1_catalog` validates resource types, record counts, and part sequencing; `map_gm1_binding` / `map_gm1_placement` resolve a local image/part rectangle without guessing atlas offsets.

## Explicit limits

This PASS is **not** a completed terrain renderer. It proves the section's DCL framing/CRC, the 80,400-value count, zero unmapped IDs, and referenced-record metadata for this MAP. It does not prove that the original retail engine consumes section 1002 exactly as currently hypothesized, that the reconstructed image matches the original MAP preview, or that gameplay is accepted on Xenia/physical Xbox 360.

The detailed per-record manifest is included in the Library bundle `Stronghold_MAP1002_MISSION0_GM1_METADATA_AUDIT_2026-12-05.zip`. No proprietary MAP/GM1/EXE payloads are included in this report.
