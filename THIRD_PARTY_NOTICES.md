# Third-party notices

## OpenSHC — unit terrain movement rules

- Project: https://github.com/sourcehold/OpenSHC
- Revision: `40cbb1cb78a5d1631d2d971ae26f32fe813688e8`
- License: GNU GPL version 3.0 (see the repository-root `LICENSE` file).
- Upstream source adapted: `src/OpenSHC/Map/Units/UnitsState/calculateUnitMovementSpeed.cpp`.
- Local port: `xbox360/unit_movement.c` and `xbox360/unit_movement.h`.
- Scope: terrain/climb height thresholds, road flag, moat/ford movement modifiers, negative-height recovery, and tribe movement-speed matching.
- Changes: rewritten in C17, fixed-width state, explicit validation, overflow rejection, transactional state commit, and host regression coverage. Rendering, tree spotting, combat accounting, and update-cadence side effects are not copied.
- Provenance: this is a Crusader-derived fallback. Replace it with Stronghold 2001 semantics when an original-source reference is verified under R93.

This project incorporates and adapts code from OpenSHC and is distributed under GPL-3.0.

## Sourcehold / TexEdit — Stronghold resource-format reference

- Projects: https://github.com/sourcehold/Sourcehold and https://github.com/sourcehold/TexEdit
- Reference revision: `sourcehold/Sourcehold` commit `779cc325103148eb85f1ae16790c196d50d5059e` for the named `sh.tex` section enum and UTF-16LE format conventions.
- License: MIT (upstream repository LICENSE).
- Local implementation: `game/tex_reader.c`, `game/tex_reader.h`, `game/tex_sections.h`, `game/mlb_reader.c`, `game/mlb_reader.h`.
- Scope: bounded physical-section and record indexing, UTF-16LE validation, Cyrillic detection, UTF-8 conversion, and physical MLB record-boundary parsing. The upstream project is a format reference, not a complete or fidelity-certified game engine.
- No proprietary Stronghold resource bytes or extracted source strings are copied into this repository.


## Sourcehold — Stronghold 2001 resource and text-section reference

- Project: https://github.com/sourcehold/Sourcehold
- License: MIT (repository-root `LICENSE`).
- Reference revision: `779cc325103148eb85f1ae16790c196d50d5059e` for the `TextSection` ordinal inventory; current main-menu references are `src/GUI/MainMenu.cpp` and `src/GUI/MenuUtils.cpp`.
- Adapted scope: text-section identifiers and the original campaign section layout used by `game/tex_sections.h` and `game/campaign_text.c`.
- Additional reference mapping: the eight front-end button section/index pairs in `game/main_menu_text.c` are cross-checked against `src/GUI/MainMenu.cpp` at the same revision. No proprietary text payload or upstream UI implementation is copied.
- No Sourcehold executable, Windows runtime, SDL/DirectDraw layer or binary hook is linked into the Xbox 360 XEX.
- Runtime uses the user's installed Stronghold `sh.tex` bytes and existing validated UTF-16LE reader; Sourcehold section mappings are format/reference metadata, not replacement game data.
