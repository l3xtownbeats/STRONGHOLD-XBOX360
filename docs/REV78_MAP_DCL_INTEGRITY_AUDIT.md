# Stronghold 1 — REV.78 MAP DCL integrity and cross-map audit

**Result: PASS for all compressed MAP section payloads in the available 115-map corpus.**

## Integrity result

- MAP files parsed: **115/115**
- Compressed PKWARE-DCL sections found: **4,395**
- Successful decompressions: **4,395/4,395**
- Exact decompressed-size checks: **4,395/4,395**
- Inner-section CRC32 checks: **4,395/4,395**
- Failed sections: **0**
- Container/parser failures: **0**
- Distinct section IDs in the corpus: **90**

Each compressed section was validated against its 12-byte inner header: declared uncompressed size, declared compressed payload size, and CRC32 of the decompressed bytes. The decoder was also checked against Mark Adler's documented PKWARE DCL example stream (00 04 82 24 25 8f 80 7f → AIAIAIAIAIAIA).

Raw codec-0 sections have no CRC field in this MAP wrapper and are not counted as CRC-verified.

## Cross-map findings

Decoded section payloads were SHA-256 compared across all maps.

| Section | Present | Unique decoded payloads |
|---:|---:|---:|
| 1001 | 115 | 115 |
| 1002 | 115 | 115 |
| 1003 | 115 | 115 |
| 1004 | 115 | 115 |
| 1005 | 115 | 115 |
| 1006 | 115 | 115 |
| 1007 | 115 | 115 |
| 1020 | 115 | 39 |
| 1028 | 115 | 8 |
| 1029 | 115 | 5 |
| 1099 | 35 | 1 |

Additional repeated-payload patterns and per-map hashes are recorded in the attached audit bundle generated locally.

## Numeric layout observations (not semantic assignments)

- Section **1001**: 160,800 bytes = 80,400 little-endian 16-bit values per map; 115/115 payloads differ. Observed values span 0–65,535. This is a high-priority candidate for map graphics/picture references, but its values are **not yet proven** to be direct GM1 picture IDs.
- Section **1002**: same 80,400 × 16-bit shape; values span 0–6,421.
- Section **1003**: 321,600 bytes = 80,400 × 32-bit words.
- Sections **1005** and **1006**: 80,400 bytes each, consistent with one byte per logical map cell by size alone.
- Section **1004**: 80,400 × 16-bit values; 98.63% of values are zero across the combined corpus.
- Section **1020**: 80,400 bytes; only 39 unique payloads across 115 maps.

These are byte-width and corpus observations, not proof of game-engine meaning. Do not copy Crusader-specific section semantics or GM1 registration offsets into Stronghold 1.

## Reproducibility and limits

The local audit bundle contains the read-only parser/decoder, the cross-map comparison script, JSON ledgers, and Markdown reports. The MAP corpus integrity gate is closed for these 115 maps. The next correctness gate is the actual Stronghold 1 executable-defined GM1 registration order. Until the real executable and corresponding original GM1 catalogue are scanned and reconciled, no global MAP GFX ID should be resolved by guessing or alphabetical file order. Physical Xbox 360 rendering remains untested.
