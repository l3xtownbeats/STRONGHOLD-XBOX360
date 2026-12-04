# Stronghold HD — Russian MLB overlay audit

**Decision:** the HD edition is the authoritative runtime base for `data/stronghold.mlb`. The original Stronghold 2001 MLB is a Russian text donor only; do not deploy the original MLB over the HD file.

## Verified source inputs

| Input | Bytes | SHA-256 |
|---|---:|---|
| HD `Stronghold HD/stronghold.mlb` | 86,206 | `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401` |
| Original `Stronghold 2001/stronghold.mlb` | 56,454 | `3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114` |

Both archive containers were independently SHA-256 checked against the Library intake audit; the selected HD member was extracted from the HD archive and hashed directly.

## Record-level comparison

Both files use an 18-byte per-record header with four identity fields: `field_0`, `field_1`, `field_2`, and `flags`. The 16-bit file header word is 1000 in both inputs; it is not the physical record count.

| Property | Original | HD |
|---|---:|---:|
| Physical records | 359 | 384 |
| Non-empty records | 176 | 209 |
| Empty records | 183 | 175 |
| Zero padding after final record | 4 bytes | 16 bytes |

All 176 non-empty original Russian records have a unique matching HD record identity. HD contains exactly 33 additional non-empty record identities that are absent from the original file. The many empty slots share an all-zero identity and are therefore preserved by HD position, not used as lookup keys.

## Selected private HD-RU runtime candidate

The selected private candidate is the latest independently audited 81,526-byte output:

- HD base: 86,206 bytes; SHA-256 `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401`.
- Original Russian donor: 56,454 bytes; SHA-256 `3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114`.
- Candidate: **81,526 bytes**, SHA-256 `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55`.
- 384 physical records: 175 empty and 209 non-empty; all 209 non-empty records contain Cyrillic.
- 37,298 UTF-16 code units and 16 zero-padding bytes.
- Build audit records 176 shared Russian strings copied by identity and 33 additional HD-only translations.
- The HD record identity tuple/order, empty slots and trailing padding are retained.

A previous 80,842-byte candidate (`daa2951e04dc473d04e17e8f50c5493658c8acd083c70ec291e49bb7312222ed`) is superseded for runtime staging. A direct physical comparison found identical 384-record identity/order metadata and 31 text records that differ between the two localized candidates. Keep the old verifier as `tools/localization/verify_hd_ru_mlb_80842_legacy.py` for reproducibility; do not deploy the old candidate by default.

The 33 HD-only translations are explicitly marked `translated_hd_only_pending_proofread` in the review dataset. The latest candidate is structurally accepted for runtime testing, not editorially approved for final release.

Verify a local copy with:

```sh
python3 tools/localization/verify_hd_ru_mlb.py /path/to/stronghold.mlb
```

The selected verifier pins the 81,526-byte SHA-256 and checks the 384 physical record boundaries, strict UTF-16LE, all 209 populated Cyrillic records, 175 empty slots, 37,298 code units and 16 zero-padding bytes.

## Native XEX diagnostic sample path

The active integration branch links `game/mlb_reader.c` and `game/localization.c` into the XEX target. `xbox360/localization_runtime.c` loads `game:/data/stronghold.mlb`, validates the table and audits Cyrillic coverage. The native diagnostic text browser can now navigate both sources:
- `RB + Y`: switch between HD `sh.tex` and HD-RU `stronghold.mlb`.
- In `sh.tex` mode, `RB + Left/Right` changes section and `RB + Up/Down` selects the previous/next Russian record.
- In MLB mode, `RB + Up/Down` changes one record; `RB + Left/Right` jumps 16 physical records.

The MLB lookup searches only validated Cyrillic records and returns a UTF-8-safe prefix for long strings in the bounded overlay; the full-record API remains strict and non-truncating. Host tests cover wraparound, direction and output-capacity boundaries. This is a source-browser diagnostic path, not final game UI integration: all mission IDs still need to be bound to actual briefing/objective screens, and text wrapping, font glyph coverage and physical-console rendering remain to be checked.

## Repeatable local artifact verification

The proprietary HD-RU binary remains private and is not committed to this public repository. Verify a local copy with:

```sh
python3 tools/localization/verify_hd_ru_mlb.py /path/to/stronghold.mlb
```

The selected verifier pins the 81,526-byte candidate SHA-256 and checks its 384 physical records, UTF-16LE, 175 empty slots, 209 non-empty Cyrillic records, 37,298 text code units and 16-byte zero tail. The former 80,842-byte candidate has a separate legacy verifier and is not the selected runtime file.

## Remaining acceptance boundary

Still pending: run this exact HD-RU file through the built XEX and retain the real-data runtime log and screenshot; bind every mission-text key to the correct game screen; validate glyph coverage and text layout; editor-proof the 33 newly translated HD-only descriptions; and test on physical Freeboot/RGH/JTAG hardware. No claim is made here about complete Russian localization, campaign playability or console acceptance.

Installation target: `Hdd1:\\Games\\Stronghold360\\data\\stronghold.mlb`.
