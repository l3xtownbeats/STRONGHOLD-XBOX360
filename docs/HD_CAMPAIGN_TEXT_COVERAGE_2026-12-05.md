# Stronghold HD campaign text coverage audit — 2026-12-05

**Scope:** metadata-only validation of the selected HD `data/sh.tex` against the private Russian-source keyed alignment catalogue. No extracted game strings or proprietary payloads are stored in this document or committed to the repository.

## Locked inputs

| Input | Size | SHA-256 |
|---|---:|---|
| Selected HD `data/sh.tex` | 201,000 B | `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e` |
| Private keyed alignment CSV (local audit input only) | 1,099,715 B | `6afb9283aa7a71c716dc351223298274272c839687bcc1ecfa28e628c5a1c0df` |

The alignment CSV is not included in the public repository. It carries section/index/key, HD source-string digest and match/translation status metadata alongside private text values. This report publishes aggregate counts only.

## Campaign source coverage

| Group | Sections | Nonempty records | Russian final-catalog records | Alignment result |
|---|---:|---:|---:|---|
| 21 military missions: narrative/brief/objectives/hints | 80 | 377 | 377/377 | 377 exact source matches; verified original Russian |
| 5 economic missions: shared brief + per-mission hints | 6 | 22 | 22/22 | 22 exact source matches; verified original Russian |
| Mission-name table (section 197) | 1 | 27 | 27/27 | 27 exact source matches; verified original Russian |

### Military mission section layout

The native resolver in `game/campaign_text.c` maps 21 missions to the source sections:

- Mission 1: brief 100, objectives 101, hints 102.
- Missions 2–5: four-section narrative/brief/objectives/hints groups 103–118.
- Mission 6: brief 120, objectives 121, hints 122.
- Missions 7–11: four-section groups 123–142.
- Mission 12: brief 144, objectives 145, hints 146.
- Missions 13–15: four-section groups 147–158.
- Mission 16: brief 160, objectives 161, hints 162.
- Missions 17–21: four-section groups 163–182.

The source does not provide separate narrative sections for missions 1, 6, 12 and 16. Those four omissions are intentional source-layout facts, not missing translated records. All 21 missions have brief, objective and hint sections.

### Economic mission text

The five economic missions share brief section 196 (6 records) and have individual hint sections 191–195 (2, 3, 4, 3 and 4 records respectively). All 22 populated records are Russian and exact source matches.

### Mission names

Section 197 contains one header record at index 0 and 26 mission-name records at indices 1–26:

- Indices 1–21: military campaign names.
- Indices 22–26: five additional Russian HD names aligned by order with the five economic campaign slots.

The five economic names are exposed by `stronghold_economic_mission_name_get_utf8` as data candidates. The source UI consumer for the economic campaign name list has not yet been independently established, so the mapping must not be described as a completed interactive menu binding.

## Act introductions and narrative material

The four act-introduction sections 99, 119, 143 and 159 contain 105 populated records; all 105 final-catalog records are Cyrillic Russian. Section 99/index 17 receives one curated orthography correction (`Cэр` with a Latin initial C → Cyrillic `Сэр`). The remaining 104 records are verified original Russian matches.

These act-introduction sections are audited here, but are not yet all connected to a native campaign-selection/story-screen state machine.

## Native implementation status

- `game/campaign_text.c/.h` resolves the 21 military and five economic campaign text layouts by semantic campaign, mission and text kind.
- `game/main_menu_text.c/.h` resolves eight original front-end menu labels.
- `game/dialog_text.c/.h` resolves seven quit/load/combat dialog labels, 21 military mission names and five economic mission-name candidates.
- Host tests cover all 21 military section mappings, all five economic hint mappings, all seven dialog labels, all 21 military names and all five economic-name keys.
- The diagnostic XEX currently previews the first military mission brief/objectives/hints and first names while reporting binding counts. It does **not** yet provide interactive navigation across every campaign, full narrative/cutscene sequencing, mission selection/start, or an operational objectives/HUD flow.

## Acceptance boundary

This audit establishes **candidate source-text coverage**, not complete game localization acceptance. The full native UI still needs to route every actual menu, HUD panel, building/unit/action message, campaign narrative, objective and help interaction through the runtime. Font glyph/layout checks and visual verification on the XEX are still required. Xenia results are diagnostic-only; physical Freeboot/RGH/JTAG acceptance remains open.
