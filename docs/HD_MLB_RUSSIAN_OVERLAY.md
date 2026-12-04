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

## Remaining acceptance boundary

This is a data-format and localization-overlay validation only. The runtime reader still needs to be integrated and exercised by the XEX with this HD-based file. No claim is made here about in-game display, complete localization outside `stronghold.mlb`, physical Xbox 360 launch, campaign playability, or console acceptance. The 33 newly translated HD map descriptions require editorial proofreading before release.

Installation target when integrated: `Hdd1:\\Games\\Stronghold360\\data\\stronghold.mlb`.
