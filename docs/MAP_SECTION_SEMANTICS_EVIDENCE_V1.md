# MAP Section Semantics Evidence Matrix V1

Audit date: 2026-12-05

## Scope and pinned reference

This is a read-only source audit of the existing Xbox MAP implementation and the public reverse-engineering project:

- Reference repository: `sourcehold/sourcehold-maps`
- Audited upstream commit: `4f54a802b622180aab99e2767d8f27b723429def`
- Upstream license: **GPL-3.0** (repository metadata and LICENSE).
- Target baseline: `l3xtownbeats/STRONGHOLD-XBOX360`, branch `main`.
- Target files inspected: `xbox360/map_decode.c`, `xbox360/map_directory.c`, `xbox360/map_tiles.c`, their headers, and `MAP_FORMAT_XBOX360.md`.

No proprietary maps, saves, assets, or archives were extracted. No code was copied from the GPL-licensed project.

## Legal boundary

`sourcehold-maps` is GPL-3.0. Treat it as an external research reference, not a permissively licensed code dependency. **Do not copy or translate its Python implementation into the Xbox C/C++ target** without an explicit GPL compatibility decision for the entire distributed target and its dependencies. The separate `sourcehold/Sourcehold` engine has an MIT license, but that does not change the license of this separate map tooling repository.

Use independently written implementations based on verified file-format facts, maintain provenance, and keep the GPL source separate. This document contains observations and short factual descriptions, not copied implementation code.

## Confirmed target-side implementation

The current Xbox target already has three distinct MAP layers:

1. `map_decode.c`: bounded decode of the first preview section, PKWARE-DCL decompression, RGB555 palette expansion and CRC reporting.
2. `map_directory.c`: bounded structural parse of the description/U-block sequence and section directory, validation of 100/150-slot directory variants, section ranges, duplicate IDs and overlapping ranges, plus bounded section access/decompression.
3. `map_tiles.c`: checked typed access to 80,400 serialized tile values and conversion from serialized index to target tile/lattice coordinates.

These modules establish container structure and byte access. They do **not** by themselves establish the gameplay meaning of each section or prove that every section layout is identical between Stronghold 1 and Crusader.

## Section evidence matrix

The upstream section registry and section classes provide useful evidence for stored element widths and broad data families. They do not prove every gameplay semantic claimed by community notes.

| Section ID | Upstream class evidence at pinned commit | What is actually established | Stronghold 1 confidence |
|---|---|---|---|
| 1001 | `Section1001`: tile-compressed, 16-bit elements | A compressed tile-indexed 16-bit layer | Structural/type evidence only; semantic mapping needs SH1 fixture validation |
| 1002 | `Section1002`: tile-compressed, 16-bit elements | A compressed tile-indexed 16-bit layer | Structural/type evidence only; terrain/resource meanings need SH1 validation |
| 1003 | `Section1003`: tile-compressed, 32-bit elements | A compressed tile-indexed 32-bit layer | Do not treat every value as a building ID without SH1 evidence |
| 1004 | `Section1004`: tile-compressed, 16-bit elements | A compressed tile-indexed 16-bit layer | Object/vegetation meaning needs SH1 validation |
| 1005 | `Section1005`: tile-compressed, 8-bit elements | A compressed tile-indexed byte layer | Height/stair meaning is a candidate; confirm with SH1 fixtures |
| 1006 | `Section1006`: tile-compressed, 8-bit elements | A compressed tile-indexed byte layer | Movement/direction meaning is a candidate; confirm with SH1 fixtures |
| 1008 | `Section1008`: uncompressed tile layer, 16-bit elements | An uncompressed tile-indexed 16-bit layer | Texture variation interpretation needs SH1 validation |
| 1013 | Array of 812-byte Building records | Upstream source explicitly comments that this class does **not** work for Stronghold, only SHC | **Not accepted as SH1 building records** |
| 1014 | Array of 156-byte Tree records | Tree-shaped record model exists in the reverse-engineering project | SH1 applicability not established by this class alone |
| 1015 | Array of 1,168-byte Unit records | Upstream source explicitly comments that this class does **not** work for Stronghold, only SHC | **Not accepted as SH1 unit records** |
| 1016 | Array of fixed-size 820-byte stub records | Opaque fixed-size records; class is named `Stub1016` | Unknown |
| 1022 | Array of 14,836-byte PlayerData records | Player-like data structure with several annotated fields | SH1 field offsets and semantics require validation |
| 1023 | Key/value section; key named `TIME1`, marked incomplete | Some time-related DWORD mapping is proposed | Incomplete; not authoritative |
| 1017 and other registered IDs | Key/value, tile, or array section classes | Data shape depends on each class | Must be assessed individually; registry membership is not proof of SH1 support |

### Critical warning: Crusader-only object layouts

The upstream comments on `Section1013` (Building) and `Section1015` (Unit) explicitly state that those record layouts do not work for Stronghold 1 and are only for Stronghold Crusader. These layouts must not be used to decode Stronghold 1 campaign buildings or units. This is a concrete reason not to infer the original Stronghold gameplay entity model from the Crusader map catalogue.

The upstream building record includes experimental offsets for type, owner, UID, location, width, health and a 6×6 location array. Those offsets are research notes within a Crusader-only class, not validated Stronghold 1 field definitions or a complete building lifecycle. The unit record likewise contains offsets for owner, unit type and location, but is explicitly Crusader-only.

## Coordinate system evidence

The upstream project describes a diamond/triangular serialized tile layout and supplies coordinate conversion code plus tests. The Xbox target independently implements the inverse serialized-index mapping in `map_tiles.c`.

Important limitations:

- The upstream coordinate test loads a Crusader map fixture (`xlcr.map`), not a verified Stronghold 1 campaign map.
- A successful round-trip on the 80,400-index grid validates coordinate arithmetic, not terrain semantics, building footprints, collision, or placement legality.
- Do not infer the meaning of `tile_x/tile_y`, screen lattice coordinates, or building footprint orientation from a preview bitmap alone.
- Keep the existing exhaustive Xbox index round-trip tests; add SH1 fixture checks when authorized fixture data is available.

## Practical implementation decision

1. Keep the existing Xbox container parser and tile-index mapping; do not import the GPL Python parser.
2. Treat section IDs and widths as structural hypotheses until validated against Stronghold 1 fixtures.
3. Do not decode 1013/1015 as Stronghold 1 building/unit records using the current Crusader-specific upstream classes.
4. Build a private fixture report containing, per legally held SH1 map: file hash, directory slot count, section IDs, compressed/uncompressed sizes, CRC status, element count, and candidate typed-array invariants. Keep copyrighted map bytes and extracted proprietary data out of public GitHub.
5. For each candidate section, compare at least multiple SH1 maps (campaign and skirmish/custom if lawfully available), verify expected 80,400 tile counts where applicable, and correlate controlled map variations before assigning gameplay semantics.
6. Only after section semantics are confirmed should they feed terrain rendering, placement validation, economy, building entities or simulation.

## Evidence references

- `sourcehold/sourcehold-maps` README: describes the project as reverse engineering the map format of Stronghold and Stronghold Crusader; machine-readable structure definitions and map tools.
- `sourcehold/maps/Directory.py`: directory slot arrays and section dispatch.
- `sourcehold/maps/sections/__init__.py`: section registry.
- `sourcehold/maps/sections/section1001.py` through `section1008.py`: tile-layer element types.
- `sourcehold/maps/sections/section1013.py`: explicit Crusader-only warning for Building.
- `sourcehold/maps/sections/section1015.py`: explicit Crusader-only warning for Unit.
- `sourcehold/maps/sections/objects/__init__.py`: experimental record layouts and offsets.
- `sourcehold/world/TileLocationTranslator.py` and `tests/maps/test_coordinates.py`: coordinate conversion reference and Crusader fixture test.
- Target `MAP_FORMAT_XBOX360.md`: current format notes, including explicit statement that campaign gameplay map loading is incomplete.

## Conclusion

The map container and tile-grid foundations are real and already partly implemented in the Xbox target. The remaining risk is semantic, not merely decompression: section meaning and Stronghold 1 record layouts must be proven against Stronghold 1 fixtures. The GPL-3.0 reference is valuable for research but is not a code-import source for the current target. In particular, Crusader-only building/unit records are excluded from the Stronghold 1 implementation plan.
