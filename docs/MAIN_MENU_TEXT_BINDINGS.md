# Stronghold 2001 main-menu text bindings

**Status:** semantic text-key resolution and diagnostic rendering of all eight labels are implemented and host-tested. The original interactive front end is still pending.

The key map below was cross-checked against the eight entries in the `MAIN_MENU` portion of Sourcehold's MIT-licensed `src/GUI/MainMenu.cpp` at revision `779cc325103148eb85f1ae16790c196d50d5059e`. The repository stores section/index metadata only; it does not store or publish extracted proprietary strings.

| Semantic button | HD `sh.tex` section | Record index |
|---|---:|---:|
| Exit | 5 | 5 |
| Credits | 8 | 301 |
| Tutorial | 8 | 286 |
| Combat | 8 | 226 |
| Economy | 8 | 227 |
| Map editor | 8 | 228 |
| Load game | 8 | 229 |
| Settings | 74 | 24 |

## Implementation

- `game/main_menu_text.c/.h` owns the eight-item semantic enum and bounded key resolver.
- Each label is fetched through `stronghold_localization_get_tex_utf8()` from the selected HD `sh.tex` already loaded by `xbox360/localization_runtime.c`.
- The XEX diagnostic overlay renders the eight resolved strings in their semantic order. It no longer treats the first Russian string in a section as a substitute for the whole menu.
- A diagnostic focus cursor is wired to the Xbox controller: `LB + D-pad Up/Down` wraps focus across the eight labels; `LB + A` logs `MAIN_MENU_ACTION_REQUESTED` for the focused item.
- The controller path deliberately stops at an action request. It does not claim that credits, tutorial, combat/economic campaign, map editor, load-game or settings handlers are implemented.
- `stronghold_main_menu_focus_step()` is a shared portable focus-ring helper used by the XEX; Host Tests cover forward/backward navigation, both wraparound edges and invalid direction/item values.
- The host regression fixture verifies all eight exact key pairs, that each key routes to its own record, and that invalid enum values / output arguments fail safely.
- Fast Track builds and runs `game/tests/test_main_menu_text.c` with strict `-Wall -Wextra -Werror`. The Xbox runtime contract also checks that the focus state is available before the first overlay draw and that the focus/confirm chords remain bound.

## Acceptance boundary

This closes the main-menu **text-key binding and native diagnostic rendering** slice only. It does not implement the original TGX/GM1 button art, hit regions, button animation, focus/highlight states, controller navigation, click/selection handlers, load dialog, credits screen, settings screen or transitions to campaign modes. Those require separate native front-end state/rendering work and tests with actual HD assets. The host fixture confirms addressing and conversion, not the exact contents of the private mounted HD source on the console.
