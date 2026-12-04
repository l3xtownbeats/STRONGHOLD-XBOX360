# Stronghold 2001 main-menu text bindings

**Status:** source-key resolver and runtime text lookup are implemented and host-tested. The XEX diagnostic overlay can render all eight resolved labels from the mounted HD `sh.tex`. This is not yet the interactive original front end.

## Key map

The mapping was cross-checked against the eight entries in the `MAIN_MENU` portion of Sourcehold's MIT-licensed `src/GUI/MainMenu.cpp`, revision `779cc325103148eb85f1ae16790c196d50d5059e`. The repository stores only section/index metadata; it does not store extracted proprietary strings.

| Semantic button | `sh.tex` section | Section ordinal | Record index |
|---|---|---:|---:|
| Exit | Main Menu | 5 | 5 |
| Credits | Buildings | 8 | 301 |
| Tutorial | Buildings | 8 | 286 |
| Combat | Buildings | 8 | 226 |
| Economy | Buildings | 8 | 227 |
| Map editor | Buildings | 8 | 228 |
| Load game | Buildings | 8 | 229 |
| Settings | Game Options | 74 | 24 |

## Runtime behavior

- `game/main_menu_text.c/.h` owns the semantic enum and bounded key resolver.
- Each label is fetched through `stronghold_locale_get_utf8`; no translated string is hardcoded in the XEX.
- The XEX diagnostic overlay requests all eight labels from the selected HD `sh.tex` at startup.
- Host tests verify all eight section/index pairs, invalid IDs, and successful routing through the existing locale runtime using synthetic UTF-16LE fixture records.

## Acceptance boundary

This closes the first main-menu **text-key binding** slice only. It does not implement the original TGX/GM1 main-menu art, hit regions, button animation, controller focus, click/selection actions, load dialog, credits, settings screen or transitions to campaign modes. Those require separate native front-end state/rendering work and must be tested with the actual HD assets on hardware. A green synthetic host test does not verify the private game file is mounted in CI.


## Dialog and campaign-list text bindings

The same Sourcehold reference revision's `src/GUI/MenuUtils.cpp` supplies the key consumers for three more native UI groups:

| UI consumer | Section | Record |
|---|---:|---:|
| Quit dialog title | Main Menu (5) | 5 |
| Quit dialog Yes | Game Options (74) | 22 |
| Quit dialog No | Game Options (74) | 23 |
| Load dialog title | Game Options (74) | 2 |
| Load dialog save-name column | Game Options (74) | 27 |
| Load dialog date column | Game Options (74) | 28 |
| Combat campaign list title | Main Menu (5) | 15 |
| Military mission names | Mission Names (197) | 1–21 |

`game/dialog_text.c/.h` resolves these keys through the retained HD locale runtime. Host tests verify every dialog binding and all 21 1-based mission-name indices using synthetic UTF-16LE records. The XEX diagnostic text layer reports the number of successful lookups and previews the first mission name.

This does not implement modal-dialog layout, load-slot enumeration, campaign selection/navigation, or mission start actions. Those remain separate runtime/UI work.


## Economic campaign mission-name candidates

The private HD keyed alignment catalogue contains 26 nonempty Russian records in `T_MISSION_NAMES` (section 197). Sourcehold's `CombatMenuDialog` directly consumes indices 1–21 for the military campaign list. The final five records, indices 22–26, are source-matched Russian HD text and align by order with the five economic campaign slots represented in `game/campaign_text.c`.

The native resolver exposes these through `stronghold_economic_mission_name_get_utf8`. This is a data-key alignment, not yet proof of the original economic campaign list's UI consumer. All five are counted and previewed separately in the diagnostic XEX; their final interactive front-end binding remains open.
