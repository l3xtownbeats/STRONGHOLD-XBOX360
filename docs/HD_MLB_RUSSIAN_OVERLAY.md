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

## Private HD-RU output

A private localized output was generated with HD as the structural base:

- The HD record order, all 384 record identities, per-record metadata, 175 empty slots, and 16-byte zero tail were retained.
- 176 shared texts were copied from the original Russian MLB by record identity, not by physical index.
- The 33 HD-only non-empty strings were translated into Russian.
- Only each record's UTF-16LE text-length field and text payload were rewritten.
- Output: `stronghold.mlb`, 80,842 bytes.
- SHA-256: `daa2951e04dc473d04e17e8f50c5493658c8acd083c70ec291e49bb7312222ed`.

The binary and its full machine-readable audit remain private working artifacts and are not included in this public repository.

## Validation performed

- Both input SHA-256 values matched the extracted files.
- All 384 output record boundaries parsed successfully.
- UTF-16LE decoding and surrogate validation passed.
- All 384 HD record identities and their order match the HD input exactly.
- All 175 empty slots and the 16-byte zero padding were retained.
- Every one of the 209 non-empty output records contains Cyrillic text; no non-empty record was left in English-only form.
- A C17 host harness compiled with `-Wall -Wextra -Werror` and reported: `PASS header=1000 records=384 nonempty=209 cyrillic=209 empty=175 padding=16 bytes=80842`.

## Separate private 81,526-byte candidate

A second independently generated HD-structure candidate exists in the private working package. It is deliberately tracked separately from the 80,842-byte output above:

- Output: 81,526 bytes.
- SHA-256: `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55`.
- 384 physical records: 175 empty and 209 non-empty; all 209 non-empty records contain Cyrillic.
- 37,298 UTF-16 code units and 16 zero padding bytes.
- Its standalone private-file validation passes strict UTF-16LE decoding, record-boundary checks and exact hash/size/count checks.

Verify a local copy with:

```sh
python3 tools/localization/verify_hd_ru_mlb_candidate_81526.py /path/to/stronghold.mlb
```

This validator pins the 81,526-byte candidate and is not interchangeable with `verify_hd_ru_mlb.py`, which pins the separate 80,842-byte file. The two candidates must not be renamed, mixed or overwritten. The exact output hash validates one binary, while preservation of source record identities/order is supported by the private generation audit. A single canonical runtime file still needs to be selected and then exercised by the XEX; neither candidate is staged by the current Xenia original-source workflow.

## Native XEX diagnostic sample path

The active integration branch links `game/mlb_reader.c` and `game/localization.c` into the XEX target. `xbox360/localization_runtime.c` loads `game:/data/stronghold.mlb`, validates the table and audits Cyrillic coverage. The diagnostic overlay obtains and displays the first non-empty Russian MLB record that fits its bounded UTF-8 preview buffer. Host tests cover the lookup API and the too-small-buffer case.

This is a bounded native text-retrieval/display check, not complete in-game localization: all mission IDs still need to be bound to their actual briefing/objective screens, and text wrapping, font glyph coverage and physical-console rendering remain to be checked.

## Repeatable local artifact verification

The proprietary HD-RU binary remains private and is not committed to this public repository. Verify a local copy with:

```sh
python3 tools/localization/verify_hd_ru_mlb.py /path/to/stronghold.mlb
```

The verifier pins the approved 80,842-byte output SHA-256 and checks its 384 physical records, UTF-16LE, 175 empty slots, 209 non-empty Cyrillic records, 36,956 text code units and 16-byte zero tail. The exact output hash also binds the final record bytes; the generator audit is the evidence for preservation of the HD record identities/order during overlay creation.

## Remaining acceptance boundary

Still pending: run this exact HD-RU file through the built XEX and retain the real-data runtime log and screenshot; bind every mission-text key to the correct game screen; validate glyph coverage and text layout; editor-proof the 33 newly translated HD-only descriptions; and test on physical Freeboot/RGH/JTAG hardware. No claim is made here about complete Russian localization, campaign playability or console acceptance.

Installation target: `Hdd1:\\Games\\Stronghold360\\data\\stronghold.mlb`.
