# REV.77 — Stronghold 1 MAP corpus structural audit

**Result: PASS.** A read-only independent structural scan parsed all **115/115** MAP files in the staged Stronghold 1 private asset tree. No malformed containers, duplicate section IDs, out-of-range section payloads, or overlapping section-data ranges were found.

## Corpus facts

- 115 MAP files; 10,109 section entries.
- 90 distinct section IDs.
- Every map uses a 2,036-byte directory with 100 section slots.
- Per-map section counts range from 78 to 89: 64 maps have 88 sections, 35 have 89, five have 87, five have 86, four have 85, and one each have 78 and 79.
- Compression flags: 4,395 PKWARE-DCL sections and 5,714 raw sections.
- U1–U4 payload sizes: `[8,28,93,12]` in 107 maps; `[8,28,93,8]` in six; `[8,28,93,4]` in one; `[8,28,93,0]` in one.

## High-confidence structural observations

The following are sizes only, not semantic labels:

| Section ID | Presence | Uncompressed size |
|---:|---:|---:|
| 1001, 1002, 1004, 1007, 1009, 1010, 1012, 1021, 1026, 1033, 1036 | 115/115 | 160,800 bytes each |
| 1003 | 115/115 | 321,600 bytes |
| 1005, 1006, 1020, 1028, 1029, 1030, 1037, 1043, 1045, 1049 | 115/115 | 80,400 bytes each |
| 1013 | 115/115 | 712,000 bytes |
| 1014 | 115/115 | 312,000 bytes |
| 1015 | 115/115 | 1,566,000 bytes |
| 1016 | 115/115 | 260,000 bytes |
| 1027 | 2/115 | 289,332 bytes, raw |
| 1064 | 115/115 | 16,000–32,000 bytes, raw |
| 1099 | 35/115 | 120,000 bytes |

Sections 1084–1093 form a partially populated tail: presence falls from 114/115 at 1084 to 99/115 at 1095; section 1099 appears in 35/115. These must be treated as optional until their role is established.

## Validation performed

For every MAP: checked magic, preview block bounds, description block bounds, U1–U4 framing, directory signature and exact directory size, section count, each section's uncompressed/stored sizes and compression flag, section-data bounds, duplicate IDs, and pairwise overlaps.

**Not yet performed:** decompression of all 4,395 PKWARE-DCL payloads and verification of their embedded CRCs. The structural PASS must not be interpreted as a payload-integrity PASS or gameplay-semantic proof.

## Engineering guardrails

- Do not copy Crusader-specific executable addresses or section layouts into Stronghold 1.
- Do not assign semantics from ID numbers or byte lengths alone.
- Preserve optional/missing section behavior; do not require section 1027 or the 1084+ tail globally.
- Next gate: decode all compressed sections with the existing PKWARE-DCL implementation, verify every CRC, then compare decoded data distributions across paired MAPs before writing typed gameplay decoders.

## Reproducibility

The full per-file SHA-256, directory metadata, section inventory, and size/codec facts are in the generated audit JSON supplied with the REV.77 progress bundle. The local scanner is research_map_corpus_audit.py; it does not modify source MAP files.