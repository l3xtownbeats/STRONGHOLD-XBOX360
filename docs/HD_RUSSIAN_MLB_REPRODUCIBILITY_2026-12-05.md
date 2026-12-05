# Reproducible Stronghold HD Russian MLB overlay — 2026-12-05

## Inputs

| Input | Bytes | SHA-256 |
|---|---:|---|
| Selected Stronghold HD `data/stronghold.mlb` base | 86,206 | `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401` |
| `HD_MLB_RU_TRANSLATION_REVIEW.csv` | 130,130 | Library source file; contains all 384 record identities, flags and text values |
| Rebuilt Russian HD-layout output | 81,526 | `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55` |

The original 2001 `stronghold.mlb` was used only as the Russian text donor during localization. It is not substituted for the HD runtime base.

## Rebuild method and invariants

The localized output was rebuilt by applying the CSV text values to the selected HD base by the three-field record identity tuple, preserving the original record flags and ordering. The format retains its 18-byte per-record headers and UTF-16LE text payloads.

All 384 identities and flags matched the HD base. The resulting binary was independently hashed and checked with `verify_hd_ru_mlb_candidate_81526.py`.

## Independent verification

| Check | Observed |
|---|---:|
| Output size | 81,526 bytes |
| Leading WORD | 1000 |
| Physical records | 384 |
| Populated Russian records | 209 |
| Empty records preserved | 175 |
| Populated records with Cyrillic | 209 / 209 |
| UTF-16LE code units | 37,298 |
| Trailing all-zero padding | 16 bytes |
| SHA-256 | `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55` |
| Verifier | PASS |

The earlier 80,842-byte candidate with SHA-256 `daa2951e04dc473d04e17e8f50c5493658c8acd083c70ec291e49bb7312222ed` is historical and must not be treated as the current candidate.

## Translation review

The 209 populated records consist of 176 Russian strings copied from the original source by record identity and 33 newly translated HD-only descriptions. The 33 new descriptions remain marked `PENDING_HUMAN_PROOFREAD`. An editorial worksheet flags three agreement issues involving the character names «Свинья» and «Змея» for manual decision; the verified binary was not silently altered.

## Scope and acceptance boundary

This is a reproducible localized data overlay, **not a complete game build**. The private binary is not committed to the public repository. This local reconstruction does not establish a private-source CI mount or runtime loading by the XEX. End-to-end menu/campaign binding, visual text acceptance, all-game localization, Xenia with real game data, and physical Xbox 360 Freeboot/RGH/JTAG testing remain open.

The matching standalone overlay and package were produced in the user's working environment; install only alongside the matching Stronghold HD runtime data after taking a backup.