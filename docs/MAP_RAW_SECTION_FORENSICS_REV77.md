# Stronghold 1 MAP raw-section forensic inventory

**PASS:** inventoried raw sections in 115 MAP files from the staged private asset corpus. Inputs were read-only. The extracted 115 files were independently SHA-256 checked against the prior structural-audit manifest: **115/115 exact matches, 0 missing, 0 mismatches**.

This report records byte-level facts only. It does not assign gameplay semantics to section IDs.

| ID | Maps | Size variants | Unique payloads | Nonzero bytes (representative sample) | Byte entropy (sample) |
|---:|---:|---|---:|---:|---:|
| 1008 | 115 | 160,800 | 109 | 159,969 | 7.81 bits/byte |
| 1017 | 115 | 28 | 39 | 4 | 0.81 |
| 1023 | 115 | 19,752 (113); 10,472 (2) | 115 | 150 | 0.10 |
| 1027 | 2 | 289,332 | 2 | 93 | 0.01 |
| 1040 | 115 | 40,016 | 115 | 39,805 | 7.81 |
| 1058 | 115 | 100 | 74 | 0 | 0.00 |
| 1059 | 115 | 40 | 33 | 0 | 0.00 |
| 1064 | 115 | 32,000 (113); 16,000 (2) | 8 | 0 | 0.00 |
| 1065 | 115 | 100 | 40 | 0 | 0.00 |
| 1073 | 115 | 200 | 39 | 100 | 1.00 |
| 1078 | 115 | 32 | 2 | 7 | 1.37 |
| 1079 | 115 | 32 | 66 | 5 | 0.84 |

The full inventory includes all 51 raw section IDs and every per-map payload SHA-256, nonzero-byte count, entropy, and prefix/suffix sample in the accompanying JSON audit.

## Findings and guardrails

- Section 1008 is 160,800 bytes in all 115 maps (80,400 little-endian 16-bit words by size); its payloads are map-specific and byte entropy is near the maximum observed. Length alone does not establish that it is a tile layer.
- Section 1040 is 40,016 bytes in all maps and also has near-maximal byte entropy. Its structure and purpose remain unknown.
- Section 1023 is sparse: only 150 nonzero bytes in the representative sample despite a 19,752-byte payload. Two maps use a shorter 10,472-byte variant.
- Section 1064 is all-zero in the sampled payloads; its size is 32,000 bytes in 113 maps and 16,000 bytes in two.
- Many 4-byte raw sections are small scalar/flag-like values, but no semantic names are inferred.

## Limits and next gate

This audit does not decode PKWARE-DCL sections, validate their embedded CRCs, or prove gameplay semantics. Next: decode all compressed payloads, verify CRCs, then compare candidate arrays against the known MAP dimensions and the executable-derived GM1 registry. Do not bind section 1008 or 1040 to gameplay structures based on length alone.