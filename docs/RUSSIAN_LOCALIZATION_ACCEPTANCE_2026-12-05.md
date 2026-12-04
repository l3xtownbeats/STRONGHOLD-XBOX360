# Russian localization — coverage and acceptance audit

**Date:** 2026-12-05  
**Target:** Stronghold 2001 native Xbox 360 Freeboot/RGH port  
**Scope:** metadata-only audit of the locked text sources and private localization candidates. No proprietary source text, source archive, translated text payload or binary catalog is included in this document or public repository.

## Executive status

The audited source catalogues now have complete *record-level text coverage*:

| Source domain | Locked/selected source | Non-empty items | Russian candidate coverage | Current evidence |
|---|---|---:|---:|---|
| UI, game strings, campaign text | Original 2001 `sh.tex` | 2,927 | 2,927 / 2,927 (100%) | SHLC v1 private candidate; complete key/source-hash coverage |
| Help system | Bilingual Streaming Assets catalogue | 135 pages | 135 / 135 (100%) | Every Russian page has non-empty title/body and Cyrillic |
| Mission and map descriptions | HD `stronghold.mlb` runtime base | 209 | 209 / 209 (100%) | 176 original Russian strings joined by record identity; 33 HD-only records translated |

**Important:** this is 100% text-catalogue coverage for these three audited sources. It is not yet 100% end-to-end in-game localization. Runtime binding, font/glyph proof, graphics-baked text, help image delivery, mission-context proofreading and physical-console visual acceptance remain open.

## 1. Original `sh.tex` and SHLC v1

Canonical source: original Stronghold 2001 `sh.tex`.

- Size: 205,026 bytes.
- SHA-256: `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110`.
- Physical sections: 249.
- Physical string slots: 3,178.
- Non-empty records: 2,927.
- Empty slots: 251.
- Records already containing Cyrillic: 2,825.
- Non-Cyrillic populated records: 102.

The 102 non-Cyrillic entries were classified instead of counted as translated prose:

| Classification | Count | Treatment |
|---|---:|---|
| Repeated `Free text line` placeholders | 44 | Russian placeholder text |
| Brand/copyright/service names | 3 | Preserved as proper names |
| Reserved `XXXX` placeholders | 2 | Preserved as placeholders |
| Translator note | 1 | Curated Russian note label |
| Numeric, punctuation, whitespace and format markers | 52 | Preserved as invariant data |

A mixed-script scan found 62 records with Latin tokens. These consist mainly of the 44 repeated placeholders, product/service names, protocol/file identifiers, Roman numerals and a single Latin-lookalike typo corrected in the private candidate. Remaining tokens such as GameSpy, DirectPlay, IP, SCN, readme and Roman numerals are treated as names/identifiers, not untranslated sentences.

Private SHLC v1 candidate:

- Entries: 2,927.
- Size: 212,734 bytes.
- CRC32: `89d89ed5`.
- SHA-256: `598c0a2baab2dc12659b5321e0ca2622aba56c7b1d9b6969973a9bd5b7b3b6b2`.

The main branch contains the SHA-bound Python source extractor and SHLC v1 compiler. The inspected native Xbox C source tree does **not** yet contain an SHLC runtime reader/lookup implementation. Until that reader and all UI/game call sites are integrated, SHLC is a compiled private candidate, not a running game locale.

## 2. Help catalogue

Source archive SHA-256: `35cb2f7ff0d1984177303b7383a8b914e2688d92b92c16a6ea451c68952c98e4`.

- Pages: 135.
- Russian pages with populated title/body: 135/135.
- Russian pages containing Cyrillic: 135/135.
- Russian title/body characters: 107,662.
- English source pages: 135/135.
- Unique image filenames referenced: 98.
- Image references across localized pages: 255.
- Cross-page links: 409.

Page categories: 57 building, 30 mission, 19 unit, 11 article, 10 navigation and 8 concept pages.

The Russian help text catalogue is complete at page level, but the referenced image assets, stylesheet and bundled font have not been verified as staged in the Xbox runtime. Several help pages also retain PC keyboard terminology (for example, SHIFT); those controls need Xbox 360-specific adaptation, not literal translation.

## 3. HD `stronghold.mlb` Russian overlay

The selected runtime base remains the HD edition's MLB. The original 2001 MLB is only the Russian text donor; never replace the HD structural base with the original file.

- HD base: 86,206 bytes; SHA-256 `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401`.
- Original Russian donor: 56,454 bytes; SHA-256 `3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114`.
- HD physical structure: 384 records; 209 non-empty; 175 empty; 16 zero-padding bytes.
- 176 shared Russian strings copied by record identity, not by physical index.
- 33 HD-only strings translated into Russian.

A new private candidate was generated from the HD base. It preserves all 384 record identities/order, the 175 empty slots and the 16-byte tail; all 209 non-empty output records contain Cyrillic.

Candidate file: 81,526 bytes. SHA-256: `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55`.

The 33 newly translated campaign/user-map descriptions are stored in a private review CSV with their English source, Russian candidate, physical record index and identity fields. They require Russian editorial proofreading and in-game context review before release.

## 4. Native Xbox runtime integration status

PR #27 integration branch commit `bfc57ee7289a0a6fd7bf56d65683ad8a6536c663` adds:

- `game/localization.c/.h`: bounded lookups into physical `sh.tex` section/record IDs, explicit UTF-16LE/CP1251-widened conversion to UTF-8, MLB record lookup and independent source-table audits.
- `xbox360/localization_runtime.c/.h`: loads `game:/data/sh.tex` and `game:/data/stronghold.mlb` with size caps, parses both, audits Cyrillic coverage and releases buffers safely.
- `xbox360/main.c`: diagnostic overlay obtains real strings from menu, buildings and unit-type sections and prints TEX/MLB Russian-record counts.
- `game/tests/test_localization.c`: host fixtures test section/index lookup, UTF-8 output, Russian menu preview, MLB lookup, source audits and partial-resource behavior.
- CMake links the localization modules into native/Xenia title targets; Fast Track has a strict host-test command for the new localization unit.

This is a meaningful native runtime integration step, but it is still a **diagnostic overlay path**, not the actual gameplay menu/HUD. It reads `sh.tex` and `stronghold.mlb`; it does **not** yet load the generated SHLC v1 catalog. SHLC remains a private host-built source-key catalogue until a matching native SHLC reader is deliberately added.

Fast Track run [47417965862](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47417965862) for commit `bfc57ee` was still pending at the audit snapshot. Do not mark this commit's host/XEX/Xenia integration as PASS until the result is complete. The more recent run [47418075733](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47418075733) was in progress for a subsequent commit at the snapshot; its result is also pending. No physical Xbox 360 run is recorded.

The current runtime loader does not cryptographically enforce the two expected source hashes. A release-stage Russian data manifest must pin the exact `sh.tex` and HD-base Russian overlay MLB bytes used for the executable/package. The verified local MLB candidate has SHA-256 `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55`; it has 209/209 populated records containing Cyrillic, but its 33 HD-only descriptions still require editorial proofreading before acceptance.

## 5. Remaining 100% localization gates

1. Implement and integrate a bounded native SHLC v1 reader with key lookup and UTF-8 output.
2. Bind every populated section/record to its actual UI, HUD, building, unit, notification, campaign, objective, tooltip, help, save-name and error-message call site. All 249 sections must remain addressable; 19 currently have numeric-only section IDs.
3. Audit C/C++ string literals and resource references for player-facing English text outside `sh.tex`, `stronghold.mlb` and help.
4. Proofread the 33 new HD MLB translations against the relevant mission/map context.
5. Verify every Russian help image, page link, stylesheet and font asset is present and resolves in the runtime.
6. Inventory text baked into TGX/GM1/PNG artwork, startup/campaign images, logos, buttons and other UI textures; translate or replace every player-visible English graphic.
7. Extract the actual runtime font atlas/glyph table and prove coverage for all used Cyrillic and symbols, including Ё/ё, №, punctuation, typographic quotes/dashes, percentages and controller labels.
8. Adapt keyboard-centric help/control wording to the Xbox 360 controller scheme.
9. Validate Russian rendering at 1280×720: no mojibake, missing glyphs, clipping, overlap, truncation or illegible wrapping. Retain screenshots for every menu/help/campaign/HUD text class.
10. Inspect localized speech, subtitles and Bink/FMVs separately. Do not call audio localized unless Russian voice/subtitle assets are actually present and verified.
11. Run the complete localized flows on a physical Freeboot/RGH console and retain the exact XEX SHA-256, data manifest, dashboard/kernel, scenario, screenshots and log.

## Acceptance rule

The Russian localization gate is closed only when the approved translation/invariant inventory is complete, no untranslated player-facing English remains, all text keys are actually bound in the game, all glyphs and layouts pass at 720p, help/graphic assets resolve, and physical-console screenshots/logs prove the result.

**Current verdict:** 100% candidate text coverage for the 2,927 `sh.tex` records, 135 help pages and 209 non-empty HD MLB records. End-to-end game localization remains **IN PROGRESS**, not PASS.
