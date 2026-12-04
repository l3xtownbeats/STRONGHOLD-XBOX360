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

## xVerter — local GOD delivery dependency

- Project: https://github.com/blank-query/xverter
- Revision: `41e4bc75977a2e864c2faca0fa1e7943de7daf28`
- Version: 1.5.0
- License: MIT (upstream LICENSE).
- Use: runtime packaging dependency only for `tools/release/build_dual_delivery.py`; xVerter source is not copied into the Xbox 360 executable.
- Scope: generate the GOD/SVOD package tree from the same directory tree as the standalone XEX; verify the complete GOD hash chain and perform file-tree round-trip comparison.
- Local tooling fails closed on incomplete original assets or mismatched package metadata. A generated local candidate is not physical Xbox 360 acceptance and does not close M-GOD.
- Proprietary original-game files remain local and are excluded from public CI/release artifacts.
