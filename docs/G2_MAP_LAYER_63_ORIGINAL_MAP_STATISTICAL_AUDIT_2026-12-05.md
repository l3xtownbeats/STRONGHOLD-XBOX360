# G2 — 63-map original Stronghold layer statistics (2026-12-05)

**Evidence:** [Fast Track C3 run 47185681146](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47185681146), artifact [15763339731](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47185681146/artifacts/15763339731).  
**Source:** original Stronghold 2001 InstallShield extraction, `App_Executables/Maps`.  
**Status:** statistical audit PASS; G2 remains OPEN. This report does not assign unproven semantics to MAP sections.

## Scope

- 63 original-install MAP files analysed.
- Each map contains an 80,400-element serialized tile domain.
- Candidate sections 1036 and 1037 were decompressed and CRC-checked as part of the C3 data audit.
- Sections 1001, 1002, 1003, 1005, 1006, 1036, 1037 and 1045 were validated where compressed. Section 1008 is a raw payload; it is not described as a DCL+CRC pass.
- These 63 files are maps found in the original installation set, not necessarily all official campaign missions.

## Layer findings

| Section | Type | 63-map observation | Current verdict |
|---|---|---|---|
| 1001 | u16 | 1,649–2,054 unique values; values extend to 27,751. Average count inside the 512-record GM1 range: 52,179; outside: 28,221 per map. | Direct 512-entry GM1 ordinal rejected. |
| 1002 | u16 | 294–646 unique values; maximum reaches 6,421. | Direct ordinal into 512-record `tile_land8.gm1` rejected. |
| 1003 | u32 | 80,400 elements. | Semantics unresolved. |
| 1005 | u8 | 72–208 unique values. | Semantics unresolved. |
| 1006 | u8 | 80,400 elements. | Semantics unresolved. |
| 1036 | u16 | 438–454 unique values; maximum is 62,416 in every map. | Not a direct 512-entry GM1 ordinal; encoded role unresolved. |
| 1037 | u8 | 3–13 unique values per map; 21 distinct byte codes across the set. | Flag-like and spatially structured; bit meanings unresolved. |
| 1045 | u8 | 71–154 unique values. | Do not equate with 1005 without controlled evidence. |

## Section 1037 value distribution

There are 5,065,200 elements across the 63 maps (63 × 80,400).

| Value | Count | Share | Maps present |
|---|---:|---:|---:|
| `0x00` | 4,457,337 | 87.999% | 63/63 |
| `0x02` | 395,599 | 7.810% | 63/63 |
| `0x04` | 64,213 | 1.268% | 58/63 |
| `0x08` | 60,669 | 1.198% | 54/63 |
| `0x40` | 34,953 | 0.690% | 60/63 |
| `0x10` | 33,155 | 0.655% | 41/63 |
| `0x20` | 13,757 | 0.272% | 32/63 |
| `0x0A` | 3,554 | 0.070% | 23/63 |
| `0x06` | 872 | 0.017% | 10/63 |
| `0x80` | 861 | 0.017% | 23/63 |
| `0x42` | 115 | 0.002% | 8/63 |
| `0x01` | 70 | 0.001% | 14/63 |
| Other 9 rare codes | 44 | <0.001% | 1–5 maps each |

The rare codes are `0x12`, `0x50`, `0x48`, `0x11`, `0x90`, `0x0C`, `0x14`, `0x22`, and `0xA0`.

## Spatial coherence test

The C3 report compares values of diagonal-neighbour pairs on the diamond map lattice. The independent baseline is the expected agreement for independently arranged cells with the same marginal frequencies. Delta is observed agreement minus this baseline.

| Bit | Set cells | Mean agreement | Independent baseline | Mean delta | Maps with delta > 1 pp | Max delta |
|---:|---:|---:|---:|---:|---:|---:|
| 0 | 73 | 99.997% | 99.997% | 0.000 pp | 0/63 | 0.00 pp |
| 1 | 400,158 | 97.859% | 86.004% | 11.855 pp | 62/63 | 28.56 pp |
| 2 | 65,087 | 99.565% | 97.651% | 1.914 pp | 20/63 | 27.87 pp |
| 3 | 64,228 | 99.571% | 97.572% | 1.999 pp | 25/63 | 16.40 pp |
| 4 | 33,193 | 99.664% | 98.726% | 0.938 pp | 14/63 | 8.50 pp |
| 5 | 13,759 | 99.892% | 99.470% | 0.422 pp | 7/63 | 8.30 pp |
| 6 | 35,086 | 99.252% | 98.631% | 0.621 pp | 11/63 | 6.51 pp |
| 7 | 865 | 99.978% | 99.966% | 0.013 pp | 0/63 | 0.30 pp |

The whole-byte diagonal agreement is 88.38–99.31%, with a 96.180% mean.

**Confirmed statistical result:** bit 1 (`0x02`) has the strongest repeatable spatial autocorrelation, with a mean 11.855 percentage-point excess over its independent baseline and a >1 pp excess in 62/63 maps.

**Not confirmed:** the exact meaning of bit 1 or any other bit. Do not label it grass, forest, water, buildability, a resource, or a texture index based on this correlation alone.

## GM1 correspondence: rejected direct interpretations

- 1001 contains values outside the 512-record `tile_land8.gm1` range; a direct `1001 value → GM1 record ordinal` model is rejected.
- 1002 reaches 6,421; it cannot be a simple direct index into the 512-record `tile_land8.gm1`.
- 1036 reaches 62,416 and does not function as a direct 512-record GM1 ordinal.
- A large diversity of 1036 values remains within common 1037 code groups. The available group histograms do not establish 1037 as a one-to-one selector for 1036.
- GM1's 5,665 TYPE_TILE collections and 512 raw TYPE_TILE records are not interchangeable index spaces.

## Why G2 remains OPEN

The maps differ in many variables and are not controlled before/after experiments. These cross-map statistics establish ranges and correlations, not causal semantics.

G2 requires:
1. At least seven controlled original Stronghold 1 Map Editor before/after pairs where one known editor property changes at a time.
2. Original and changed MAP files, SHA-256 values, editor screenshots and per-cell diffs.
3. Per-element CSVs for 1001, 1002, 1036 and 1037.
4. A held-out MAP prediction using the inferred mapping.
5. A clear PASS / REJECTED / UNRESOLVED verdict for every proposed semantic mapping.

**Verdict:** 63-map statistical evidence PASS; direct 1001→512-entry GM1 ordinal REJECTED; direct 1002/1036→512-entry GM1 ordinal REJECTED; 1037 bit-field structure OBSERVED; meaning of 1037/1036 and terrain→GM1 correspondence UNRESOLVED; G2 OPEN.

## Reproducible CSVs

The downloadable companion bundle contains:
- `G2_63_Original_MAPs_Per_Map_Statistics.csv`
- `G2_1037_Bit_Spatial_Coherence.csv`
- `G2_1037_Value_Distribution.csv`
- `G2_Map_Level_Spearman_Correlation.csv`

No original MAP, GM1, EXE or other proprietary binary is included.
