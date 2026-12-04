# Dual-encoding audit of Stronghold sh.tex (2026-12-05)

**Scope:** read-only independent parse of two separately hash-identified 201,000 / 205,026-byte text resources. The original binaries are not included in this report.

## Verified inputs

| File role | Bytes | SHA-256 | Encoding | Sections | Records | Empty | Cyrillic-bearing records |
|---|---:|---|---|---:|---:|---:|---:|
| Library HD sh.tex | 201,000 | d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e | CP1251 bytes widened to 16-bit little-endian units | 249 | 2,874 | 13 | 2,759 after CP1251 decode |
| Original 2001 sh.tex | 205,026 | 6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110 | Native UTF-16LE | 249 | 3,178 | 251 | 2,825 native Unicode Cyrillic |

## Library HD CP1251 details

The 201,000-byte Library HD file is not English-only. In all 249 sections:

- 89,725 text code units and 2,874 physical records were parsed.
- 2,759 records contain Russian Cyrillic after CP1251 decoding; 74,707 Cyrillic code units in total.
- 48 code units are already Unicode above U+00FF: U+2013 (20), U+2014 (25), U+2026 (3). These must not be passed through CP1251 conversion.
- Undefined CP1251 byte 0x98 occurs 0 times.
- Fifteen sections have a terminal NUL WORD exactly at the section end, without the extra zero WORD.
- All 249 sections parsed with zero boundary errors.

Examples decoded from the real file: Янв, Январь, Типы ресурсов, Бревна, Основные настройки, Покинуть Цитадель.

## Original 2001 Unicode details

- 94,892 text code units and 3,178 physical records were parsed.
- 2,825 records contain native UTF-16LE Cyrillic.
- Punctuation U+2013 (20), U+2014 (27), U+2026 (3) is natively stored.
- All 249 sections parsed with zero boundary errors.

## Runtime evidence boundary

The completed Xenia Fast Track [47413905423](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47413905423) did **not** stage the Library HD CP1251 hash above. It staged a distinct file with the same 201,000-byte length but SHA-256 5b9440d66d454d23ea203b6d5869e374f05368c71c3bd7fce83c7f3ac0c854cf. The runtime identified that staged file as UTF-16LE:

    ASSET_MLB_SUMMARY header_word=1000 records=359 zero_padding=4 file_bytes=56454 status=OK
    ASSET_TEX_SUMMARY sections=249 strings=2874 cyrillic=2759 empty=13 encoding=UTF16LE file_bytes=201000 status=OK
    ASSET_RUSSIAN_STATUS ui=1 ui_cyrillic=2759 mission=1 mission_cyrillic=176
    assets: sh.tex=VALID sections=249 strings=2874 sample=Покинуть Цитадель

Its staged stronghold.mlb SHA-256 was 3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114. The run therefore proves runtime handling of that specific UTF-16LE Russian source and the original Russian MLB; it does not by itself prove that the separate Library CP1251 source was loaded by Xenia.

PR #27 adds a file-wide UTF-16LE/CP1251-widened reader, terminal-section boundary support, Unicode punctuation preservation, synthetic CP1251 host regression, encoding telemetry and staged text-source SHA logging. Fast Track 47413905423 passed host tests, XEX2 build and Xenia. The actual Library CP1251 file was independently audited in this report with Python; a real-file C-runtime/Xenia run using that exact hash remains a separate test target.

## Reproducible local bundle

The accompanying ZIP contains the standalone read-only auditor, a JSON summary and one CSV row per section for each input, plus SHA-256 checksums. The source .tex binaries are intentionally omitted.
