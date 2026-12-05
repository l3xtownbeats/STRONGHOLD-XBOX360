# REV.76 — MAP/GM1 correspondence audit (private-source evidence)

**Status:** partial decode verified; MAP tile-to-GM1 resource identity and atlas UVs remain OPEN.  
**Audit date:** 2026-12-04  
**Source archive:** user-provided `Stronghold - MAP + GM1 HD.rar`  
**Source archive SHA-256:** `c9841a39bbaf3f214d8a0cb1aa157b9a6f48247c29b3d47a6904c2e869d9a047`  
**Private extracted manifest SHA-256:** `a24db92eb0057e0a544305c484087b3ff07c68022c6da40f0a2754bd0f1bcb80`

No original game assets are included in this report or committed to the public repository.

## 1. MAP directory and DCL section decoding

The directory was located by validating its declared directory size, section count, five section arrays, contiguous section offsets, compressed flags, and total section payload size. For each selected MAP, sections 1001, 1002, 1003, 1036 and 1037 were decoded from their 12-byte section headers and PKWARE DCL payloads. Every decoded section matched both the directory-declared uncompressed size and the section CRC-32.

This is a private-source host analysis, not a change to the Xbox runtime parser. Directory-table structure was checked for all 115 MAP files; full DCL decompression and CRC verification of the five named sections was performed on the five sample maps listed below.

| MAP file | Source SHA-256 | Directory offset | 1001 CRC | 1002 CRC | 1003 CRC | 1036 CRC | 1037 CRC |
|---|---|---:|---|---|---|---|---|
| `mission13.map` | `1e0df6ffdfaff54b683fb144c8b2bff85ec0526d8ad864ac5cb0bd4ac85bc81d` | 23328 | PASS | PASS | PASS | PASS | PASS |
| `mission20.map` | `cd76a9ed8c82e88c188ad92f4af2d6c1dbc55f1c5d6c57f83bbc0a23fa314441` | 13434 | PASS | PASS | PASS | PASS | PASS |
| `mission34.map` | `eb8eccfeb6f94c332bcdaf9f1ab097d9415571898e7c85091e18d094fa5654c0` | 17245 | PASS | PASS | PASS | PASS | PASS |
| `mission21.map` | `cacd61509b456a203e699dae6dbf7095c38d4d5ccbd4e3913e67e398884a9a73` | 25784 | PASS | PASS | PASS | PASS | PASS |
| `Wall to Wall.map` | `99d95c4add960fa6b5b65147cf1fbd60b8569a88ffe13e5843c81b4a3d6dbe54` | 14273 | PASS | PASS | PASS | PASS | PASS |

All **115/115 MAP files** passed directory-table structural validation: the directory size and count are plausible, section IDs are nonzero and unique within the parsed range, section offsets are contiguous, compressed flags are valid, total section bytes match the directory, and all five required sections (1001, 1002, 1003, 1036, 1037) declare the expected uncompressed lengths. Directory versions in this corpus use 2,036-byte tables; section counts range from 78 to 89. This is a structural check only, not a decompression/CRC check for all 115 files.\n\nAll five deeply inspected maps contain the expected tile-domain payload sizes in the inspected sections:
- 1001: 80,400 little-endian uint16 values (160,800 bytes).
- 1002: 80,400 little-endian uint16 values (160,800 bytes).
- 1003: 80,400 little-endian uint32 values (321,600 bytes).
- 1036: 80,400 little-endian uint16 values (160,800 bytes).
- 1037: 80,400 bytes.

## 2. Observed value domains

Across the five decoded samples:

| Section | Observed unique values per map | Observed range | Interpretation |
|---|---:|---:|---|
| 1001 | 1,519–3,399 | up to 65,535 | Drawing/cache-like IDs; no verified GM1 resource order. |
| 1002 | 464–590 | up to 6,421 | Terrain/object data; not proven to be a GM1 collection ordinal. |
| 1003 | 21–49 | up to 2,684,388,352 | 32-bit terrain/building flags and values; not a direct atlas index. |
| 1036 | 438–454 | up to 62,416 | Terrain roughness/patch data; encoding still needs semantic confirmation. |
| 1037 | 5–8 | up to 160 | Small sparse terrain-texture code domain; exact mapping to GM1 files is unknown. |

Private GM1 inventory:
- 180 GM1 files, 53,986 image records total.
- 20 TYPE_TILE GM1 files, 13,264 raw tile records.
- 5,665 sequential TYPE_TILE collections after grouping multipart records.
- The largest observed section-1002 value in this sample is 6,421, which is greater than the 5,665 collection count. Therefore section 1002 cannot be used directly as a zero-based collection ordinal without an additional, evidenced translation.
- A raw-record interpretation remains possible in principle, but the global GM1 file/resource ordering has not been recovered. No ordering is inferred from filenames or filesystem enumeration.

## 3. What this proves — and what it does not

**Proven by this audit**
1. Real MAP section directories were located in five source MAPs.
2. Five relevant sections in each MAP were decompressed successfully.
3. All 25 decoded section payloads passed size and CRC-32 checks.
4. The private source contains 20 TYPE_TILE GM1 files and a known inventory of their records and multipart groups.

**Not proven**
1. Which MAP section/value selects a specific GM1 file and record.
2. Whether the selected resource is a raw TYPE_TILE record, a multipart collection, or a terrain texture family selected by a combination of sections.
3. The global resource ordering used by the original game.
4. The GM1 atlas placement and exact UV rectangle for any MAP tile value.
5. Correct pixel output in Xenia or on physical Xbox 360 hardware.



## 5. Additional private GM1 evidence: `tile_data.gm1`

A direct header/table inspection of the original private `data/gm/tile_data.gm1` found:
- SHA-256: `6fa4612e23c312f284fff8f5561c8f4748ffa8355cd3b0ec01bc08544eaa11cd`.
- File size: 182,452 bytes; GM1 type 3 (TYPE_TILE); 321 entries.
- Every entry header declares 30×16 pixels; payload sizes are 528–536 bytes.
- Entry metadata contains nontrivial `offset_x`, `offset_y`, `part`, `parts`, `tile_offset_y`, `direction`, `horizontal_offset`, and `part_width` fields. The first entry, for example, has `offset_x=2`, `offset_y=2`, `part=256`, `parts=0`, `tile_offset_y=1`, `direction=30`, `horizontal_offset=30`, `part_width=0`.

This confirms that `tile_data.gm1` is not a generic flat list of 321 interchangeable atlas tiles: the entry metadata encodes placement/part semantics and must be interpreted before using it as a lookup. It does **not** yet prove that MAP section 1002 or 1037 indexes this file. No mapping is inferred from its filename or record count.

## 6. Next evidence gate

Recover the original game's GM1 resource registration/lookup order (from a verified resource index or executable-side references), then trace the selected section fields through that order. A candidate mapping must be corroborated against multiple maps and the GM1 entry metadata/pixels before generating UVs. Until then, leave the runtime lookup and `StrongholdMapTileUv[]` unpopulated.


## 7. Typed host probe scope (REV.77 addendum)

The host-only `map_corpus_probe` now emits typed numeric statistics only for the five sections whose element widths and 80,400-element payloads are explicitly documented above:

| Section | Element width | Evidence basis |
|---|---:|---|
| 1001 | 2 bytes | Five-map decode/CRC audit and 80,400-value count |
| 1002 | 2 bytes | Five-map decode/CRC audit and 80,400-value count |
| 1003 | 4 bytes | Five-map decode/CRC audit and 80,400-value count |
| 1036 | 2 bytes | Five-map decode/CRC audit and 80,400-value count |
| 1037 | 1 byte | Five-map decode/CRC audit and 80,400-byte count |

The probe deliberately does **not** assign a typed width or compute numeric statistics for sections 1004, 1005, 1008 or 1045. They are outside the evidence table above; earlier exploratory code had included some of them without an equivalent published width/CRC evidence record. The unverified height comparison between 1005 and 1045 has therefore been removed from the probe rather than treated as a confirmed relationship.

The new statistics helper computes little-endian numeric distributions only. It does not infer terrain categories, texture indices, walkability, ownership, elevation semantics or GM1 resource identity. Any additional section may be promoted into the typed probe only after a reproducible corpus audit records its width, element count, decoded-size match and CRC result across representative MAP files.
