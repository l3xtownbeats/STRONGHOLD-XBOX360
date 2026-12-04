# REV.82 — Original Stronghold MAP section inventory

**Verified:** 2026-12-04  
**Source commit:** 71d3638a3cb9a9bb6657364efa9e4a65cb194aa9  
**Executable SHA-256:** 28e538e3d0a116ac3637d1bb20abbc80d4577a66f7ce6812e4408c9dd5718459

## Corpus-level result

The production MAP container parser and PKWARE-DCL section decoder were run over all 63 original Stronghold maps.

- 63/63 MAP containers parsed.
- 89 distinct section IDs occur across the corpus.
- 25 selected section IDs were decoded and their section CRC checks passed.
- The complete per-map SHA-256, section-presence inventory, section dimensions, compression flags and aggregate numeric distributions are stored in docs/data/STRONGHOLD1_MAP_SECTION_INVENTORY_REV82.json.

Every original map contains sections 1001-1008, 1014, 1033, 1036, 1037 and 1045. Section 1027 is present in only two maps. Additional sections 1084-1093 and 1095 occur in varying subsets of the corpus.

## Fixed-width candidate layers

Each of the following sections has exactly 80,400 values per map:

| Section | Element width | Global minimum | Global maximum | Unique values across corpus | Zero values across corpus | CRC |
|---:|---:|---:|---:|---:|---:|---|
| 1001 | 16-bit | 0 | 65,535 | 11,748 | 99 | 63/63 pass |
| 1002 | 16-bit | 0 | 6,421 | 984 | 1,100,722 | 63/63 pass |
| 1003 | 32-bit | 0 | 2,684,388,352 | 105 | 1,178,441 | 63/63 pass |
| 1004 | 16-bit | 0 | 3,865 | 3,759 | 4,987,092 | 63/63 pass |
| 1005 | 8-bit | 0 | 254 | 242 | 2,551,790 | 63/63 pass |
| 1006 | 8-bit | 0 | 255 | 175 | 4,093,665 | 63/63 pass |
| 1007 | 16-bit | 0 | 18,454 | 169 | 2,349,545 | 63/63 pass |
| 1008 | 16-bit | 0 | 32,767 | 32,768 | 200 | 63/63 pass |
| 1033 | 16-bit | 0 | 65,535 | 4,851 | 4,995,817 | 63/63 pass |
| 1036 | 16-bit | 0 | 62,416 | 454 | 2,283,660 | 63/63 pass |
| 1037 | 8-bit | 0 | 160 | 21 | 4,457,337 | 63/63 pass |
| 1045 | 8-bit | 0 | 218 | 160 | 166,553 | 63/63 pass |

These are measured types, ranges and frequency counts. They do **not** by themselves establish the semantic meaning of any section. In particular, the presence of section 1036, 1037 or 1045 in original Stronghold 1 does not prove that the cross-title Crusader interpretation applies unchanged.

## Variable-length and optional sections

| Section | Presence | Uncompressed size / pattern | Observation |
|---:|---:|---|---|
| 1014 | 63 maps | 312,000 bytes each | Compressed in every map. 312,000 equals 4,000 × 78 arithmetically, but no 78-byte record schema is claimed. |
| 1027 | 2 maps | 289,332 bytes, uncompressed | Optional large section; purpose not yet identified. |
| 1084 | 62 maps | 4 bytes | Small optional field. |
| 1085 | 61 maps | 14 bytes | Small optional field. |
| 1086-1088 | 61 maps each | 2 bytes each | Small optional fields. |
| 1089 | 61 maps | 128 bytes | Compressed small structure. |
| 1090 | 61 maps | 4 bytes | Small optional field. |
| 1091 | 61 maps | 288,932 / 289,532 / 293,136 bytes | Large compressed variable-size structure. |
| 1092 | 57 maps | 3,044 / 3,084 bytes | Compressed variable-size structure. |
| 1093 | 52 maps | 4 bytes | Small optional field. |
| 1095 | 47 maps | 4 bytes | Small optional field. |

Section 1014's size is consistent with 4,000 fixed 78-byte records, but this is only arithmetic. Section 1091 and section 1027 appear to contain large structured payloads; their record boundaries and meanings remain open.

## Terrain-research implications

1. Section 1001 is a global GM1 picture-ID layer that references 44 files across data types 1, 2, 3, 5 and 6. It is not a ground-only tile index.
2. Sections 1005, 1037 and 1045 are all byte-wide 80,400-value layers. Their histograms differ substantially; they must remain separate until their roles are proven.
3. Section 1003 is a 32-bit layer with 105 distinct values across the corpus. Do not truncate it to 16 bits.
4. Section 1008 contains all 32,768 values in its 16-bit range across the corpus; its high cardinality makes it a poor candidate for a small enum.
5. Section 1014 and the optional 1084-1095 group are likely the next high-value reverse-engineering targets, but no record schema is assumed here.

## Reproducible tooling

- tools/research/map_section_inventory.c
- tools/research/audit_map_section_inventory.py

The Python driver compiles the current project parser and decompressor with strict C17 warnings, scans the original MAP directory, and writes the compact metadata-only JSON report. No original MAP, executable, GM1 or TGX payload is committed.

## Acceptance boundary

**Closed:** original 63-map structural inventory; selected-section decoding and CRC validation; numeric distributions for the listed fixed-width candidate layers.

**Open:** prove section semantics against Stronghold 1 executable behavior or a reliable original-title reference; decode the section-1014/1091 record structures; compose the real ground and object layers; implement and visually compare the terrain renderer; complete buildings, units, simulation, campaign and Freeboot hardware acceptance.
