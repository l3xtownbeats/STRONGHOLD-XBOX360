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


## Russian HD runtime derivative

The selected HD file is now reproducibly localized without replacing it with the original edition's larger text database.

| Property | HD source | HD-RU runtime output |
|---|---:|---:|
| Bytes | 201,000 | 201,022 |
| SHA-256 | `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e` | `f5aead3ae23b6e167af0ddfa1a22abeaa5d5ba57162ae6487701121084ab02ae` |
| Sections | 249 | 249 |
| Physical records | 2,874 | 2,874 |
| Non-empty / empty | 2,861 / 13 | 2,861 / 13 |
| Cyrillic-bearing non-empty records | 2,759 | 2,804 |
| Invariant/brand records | — | 57 |

The build performs only these string edits:
- 44 indexed `Free text line` placeholders become `Свободная строка`.
- Section 86, record 116's internal translator note becomes `Дополнительные реплики пьяных`, following the existing reviewed localization entry.
- One matching unindexed fallback string at the beginning of the post-section tail is localized too. The 7,688-byte unindexed tail allocation remains the same size and is kept zero-filled after the replacement string.

All 249 section boundaries and per-section record counts are preserved. The offset table is rebuilt to reflect the changed UTF-16 code-unit lengths. The 57 remaining non-Cyrillic indexed records are classified values: three FireFly/Gamespy brand/copyright labels, numeric and punctuation/spacing values, and two reserved `XXXX` placeholders. No `Free text line` or translator-note string remains in the indexed HD table.

Build reproducibly from the selected, hash-pinned HD source:

```sh
python3 tools/localization/build_hd_ru_sh_tex.py /path/to/source-sh.tex /path/to/output-sh.tex --audit /path/to/audit.json
python3 tools/localization/verify_hd_ru_sh_tex.py /path/to/output-sh.tex
```

The direct native TEX reader remains compatible with the CP1251-widened output. The XEX diagnostic browser now browses Cyrillic records even when their full text exceeds the preview buffer: it displays a UTF-8-safe prefix and ellipsis, while the full-string lookup API remains non-truncating.

Controller diagnostic navigation: `RB + D-pad Left/Right` changes the section; `RB + D-pad Up/Down` changes the Russian record within the current section. This is a source-browser/diagnostic control, not yet the final in-game menu/HUD interaction model.

Installation resource: `Hdd1:\\Games\\Stronghold360\\data\\sh.tex`.
The paired HD-RU MLB runtime candidate remains 81,526 bytes with SHA-256 `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55`; stage it beside this file as `data/stronghold.mlb`.


## Campaign-to-HD-text section mapping

`game/campaign_text.c` now provides a typed lookup from the Stronghold 2001 campaign/milestone key to the selected HD `sh.tex` physical section. It covers:
- 21 military campaign missions: narrative (where a source section exists), briefing, objectives and hints.
- Five economic missions: shared brief plus the mission-specific economic hints.

The mapping follows the named Sourcehold `TextSection` ordinals at the MIT reference revision listed in `THIRD_PARTY_NOTICES.md`. Missing narrative/objective keys are returned as unavailable; the code does not synthesize or reuse another mission's text. The native XEX diagnostic overlay now previews the first Russian record from military mission 1 briefing, objectives and hints using the selected HD parser.

This is a source-backed section mapping and diagnostic render preview. It does not yet connect the text to mission progression, in-world objective state, campaign selection, or actual playable mission screens. The mapping must still be checked against the HD game at runtime, including the exact physical console font and 720p layout.

Host test coverage resolves all 21×4 military key combinations and all five economic brief/hint combinations, tests invalid mission numbers and absent source sections, and exercises a bounded UTF-8 preview against a synthetic HD-style TEX fixture. The preview helper skips a parenthesized section caption when the following Russian content record exists; a caption-only section returns unavailable instead of displaying the label as an objective.

The selected 201,000-byte HD source was also inspected directly: section 100 (mission 1 brief) has two non-empty records (caption, then the actual Russian briefing); section 101 (mission 1 objectives) has only its caption; section 102 (mission 1 hints) has four non-empty records (caption plus three hints). The XEX overlay therefore shows the real brief and hints and deliberately reports no objective body for mission 1 rather than presenting its caption as an objective.

## SHLC compatibility warning — do not deploy the original-source catalog

The private `locale_ru.shlc` in the 2026-12-05 localization candidate bundle was compiled from the **original 205,026-byte / 3,178-slot** `sh.tex` corpus. It is not a runtime match for the selected HD file above, which is **201,000 bytes / 2,874 physical records**. Matching section numbers alone is insufficient: section-local record indices diverge. Do not load that SHLC binary against the HD `sh.tex` or assume its 2,927 keyed entries map safely to the HD resource.

The HD port must either use the already integrated direct `sh.tex` parser/lookups or regenerate a new SHLC catalog from the exact selected HD source and a key map proven against its 2,874 physical records. The original-source SHLC remains a separate reference build only.
