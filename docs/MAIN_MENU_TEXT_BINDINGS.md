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
- `stronghold_main_menu_button_layout()` returns the source-backed 1024×768 coordinates, atlas choice, inactive frame, and optional glare metadata for each of the eight buttons. Host Tests pin every value.
- The host regression fixture verifies all eight exact key pairs, that each key routes to its own record, and that invalid enum values / output arguments fail safely.
- `tools/bake/gm1_frontend_buttons_to_shbe.py` extracts the 16 inactive/active art frames needed by the root menu from the pinned HD `icons_front_end.gm1` and `interface_buttons.gm1` sources, then writes one SHBE atlas and a per-frame manifest. It rejects any input whose SHA-256 differs from the audited source.
- `tools/tests/test_gm1_frontend_buttons_to_shbe.py` exercises literal, transparent, repeated and legacy RLE tokens, GM1 table bounds and SHBE CRC generation. Fast Track runs this test.
- Fast Track builds and runs `game/tests/test_main_menu_text.c` with strict `-Wall -Wextra -Werror`. The Xbox runtime contract also checks that the focus state is available before the first overlay draw and that the focus/confirm chords remain bound.

## Original button geometry and GM1 atlas metadata

The same Sourcehold MIT reference table provides each root-menu button's reference-canvas position and base frame. Those layout values are now exposed by `stronghold_main_menu_button_layout()` and host-tested alongside the text keys.

| Button | X | Y | Atlas | Inactive frame | Glare frames | Glare order |
|---|---:|---:|---|---:|---:|---:|
| Exit | 123 | 515 | Front-end icons | 68 | — | — |
| Credits | 433 | 594 | Interface buttons | 77 | — | — |
| Tutorial | 708 | 528 | Front-end icons | 72 | — | — |
| Combat | 186 | 212 | Front-end icons | 15 | 1–14 | 0 |
| Economy | 345 | 212 | Front-end icons | 32 | 18–31 | 1 |
| Map editor | 504 | 212 | Front-end icons | 49 | 35–48 | 2 |
| Load game | 663 | 212 | Front-end icons | 66 | 52–65 | 3 |
| Settings | 750 | 415 | Interface buttons | 88 | — | — |

Coordinates use the original 1024×768 front-end reference canvas. The layout API deliberately does not hardcode button width/height; those must be read from the matching GM1 atlas frame, then transformed through the renderer's aspect-aware logical canvas. The glare-order column gives the source animation sequence slot, not a wall-clock duration.

## HD GM1 root-menu art extraction result

A private copy of `Stronghold HD.rar` (SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`) was inspected. The two exact extracted GM1 input files are pinned by the baker:
- `gm/icons_front_end.gm1`: 1,599,644 bytes; SHA-256 `f6950a69ce2acea56b3c1479133201eb0846074d4d56453ed625e658e91010d1`; TYPE 6, 74 entries.
- `gm/interface_buttons.gm1`: 865,320 bytes; SHA-256 `98fb83fa515868ff8db0edec5eda1eb56196dd67e914f64cda03a25e8619e8de`; TYPE 1, 90 entries.

The baker's private output was `main-menu-buttons-atlas.shbe`: 1001×544 RGBA8, 2,178,200 bytes, SHA-256 `9ef05580fe415561932f93857ad15f91800f4a45e48ffa36c88c765db0d2eeb7`. The atlas contains exactly 16 frames (inactive/active for each of the eight root-menu buttons). The frame data was decoded with the token semantics from the pinned MIT reference `PodeCaradox/Gm1KonverterCrossPlatform` revision `8402c8ddd232739052ef1de059a031a7b59fdc90`.

The SHBE and generated frame manifest are private derived assets; neither was committed to the public repository. The current XEX does **not yet load or draw this new atlas**. This closes asset identification, frame extraction and repeatable bake tooling only—not final GPU composition or front-end integration.

## Acceptance boundary

This closes the main-menu **text-key binding, diagnostic focus path and private GM1 frame-bake tooling** slices only. The eight art frames have not yet been loaded by the XEX renderer. The current controller path moves diagnostic focus and logs a selection request; it does not activate menu states. Hit testing, active/inactive drawing, glare animation, real screen transitions, load dialog, credits screen, settings screen and campaign-mode handlers remain open. No physical-console display acceptance is claimed.
