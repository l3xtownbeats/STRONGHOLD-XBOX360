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

## Sourcehold — Stronghold 2001 campaign text-section reference

- Project: https://github.com/sourcehold/Sourcehold
- Reference revision: `779cc325103148eb85f1ae16790c196d50d5059e`
- License: MIT (upstream repository-root `LICENSE`).
- Adapted scope: campaign-to-`sh.tex` section mapping in `game/campaign_text.c`, based on the named `TextSection` ordinals.
- The mapping resolves 21 military missions and five economic missions; absent narrative/objective sections are explicitly rejected. The local module reads the user's selected HD `sh.tex` through the native bounded parser.
- No Sourcehold executable, Windows runtime, SDL/DirectDraw layer or binary hook is linked into the Xbox 360 XEX. No proprietary Stronghold resource bytes or extracted text strings are copied into the repository.

