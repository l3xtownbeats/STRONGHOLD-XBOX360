# Stronghold HD — selected Russian sh.tex source

**Runtime decision:** use the user's supplied Stronghold HD `sh.tex` as the authoritative runtime text table for the HD-based Xbox 360 port. Do not replace it with the original-edition `sh.tex`; retain the original file only as a comparison/reference source.

## Exact source identity

| Property | Verified value |
|---|---|
| Resource | Stronghold HD `data/sh.tex` |
| Size | 201,000 bytes |
| SHA-256 | `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e` |
| Container layout | 250 little-endian offsets / 249 text sections |
| Physical records | 2,874 |
| Non-empty / empty records | 2,861 / 13 |
| Encoding | CP1251 bytes widened into 16-bit little-endian words |
| Russian coverage after source decoding | 2,759 records across 204 sections |
| CP1251 Cyrillic code units | 74,707 |
| Sections with terminal single-NUL record | 15 |

The original-edition comparison file is 205,026 bytes, SHA-256 `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110`. It is not the selected HD runtime input.

## Parser and runtime integration

The existing `game/tex_reader.c` supports both native UTF-16LE and CP1251-widened tables. Its encoding detector uses whole-file evidence, and its decoder preserves Unicode code points above U+00FF (including typographic punctuation). It also supports the verified terminal-string form where the final UTF-16 NUL is exactly at the section boundary.

The reader is linked into the XEX target. `xbox360/localization_runtime.c` loads the runtime resource from `game:/data/sh.tex`, validates it and exposes section/record lookup and UTF-8 conversion. The user's exact file therefore fits the existing runtime path; no proprietary data payload needs to be committed to the public repository.

## Reproducible verification

Run against a local copy of the selected HD file:

```sh
python3 tools/localization/verify_hd_sh_tex.py /path/to/sh.tex
```

The verifier pins the exact size and SHA-256, parses all 249 sections with the same boundary rules, validates UTF-16LE structure, checks CP1251-widened encoding detection, and compares the physical record and Russian-coverage counts above.

## Deployment

Place this exact resource at:

```text
Hdd1:\\Games\\Stronghold360\\data\\sh.tex
```

Keep the user-supplied source archive and the Library original unchanged. Public source control contains only the verifier and audit metadata, not the proprietary `sh.tex` payload.

## Acceptance boundary

The audit proves that this HD text table is structurally readable and contains the measured Russian source strings. It does not prove that every string is bound to the correct menu/HUD/help/building/unit screen, that all glyphs are present in the rendered font, or that layout is correct at 720p. Those checks and physical Xbox 360 validation remain open. This file is a major Russian localization source, not by itself proof of a completely localized game.

## SHLC compatibility warning — do not deploy the original-source catalog

The private `locale_ru.shlc` in the 2026-12-05 localization candidate bundle was compiled from the **original 205,026-byte / 3,178-slot** `sh.tex` corpus. It is not a runtime match for the selected HD file above, which is **201,000 bytes / 2,874 physical records**. Matching section numbers alone is insufficient: section-local record indices diverge. Do not load that SHLC binary against the HD `sh.tex` or assume its 2,927 keyed entries map safely to the HD resource.

The HD port must either use the already integrated direct `sh.tex` parser/lookups or regenerate a new SHLC catalog from the exact selected HD source and a key map proven against its 2,874 physical records. The original-source SHLC remains a separate reference build only.
