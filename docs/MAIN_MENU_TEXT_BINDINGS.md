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
