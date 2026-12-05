# MAP Section Semantics Evidence Matrix V1

Audit date: 2026-12-05

## Scope and pinned reference

This is a read-only source audit of the existing Xbox MAP implementation and the public reverse-engineering project:

- Reference repository: `sourcehold/sourcehold-maps`
- Audited upstream commit: `4f54a802b622180aab99e2767d8f27b723429def`
- Upstream license: **GPL-3.0** (repository metadata and LICENSE).
- Target baseline: `l3xtownbeats/STRONGHOLD-XBOX360`, branch `main`.
- Target files inspected: `xbox360/map_decode.c`, `xbox360/map_directory.c`, `xbox360/map_tiles.c`, their headers, and `MAP_FORMAT_XBOX360.md`.

A user-provided private Stronghold 2001 archive was extracted only into the local working area for this audit. No map payload, save, asset, or archive was committed or copied to the public repository. No code was copied from the GPL-licensed project.

## Legal boundary

`sourcehold-maps` is GPL-3.0. The target repository's existing `THIRD_PARTY_NOTICES.md` already declares that the project adapts OpenSHC code and is distributed under GPL-3.0, so GPL-3.0 is consistent with the project's currently declared license posture. This audit nevertheless imports no code from `sourcehold-maps`. Any future reuse or translation must preserve the upstream copyright/license notices, pin the exact source revision, record the derivative changes, and confirm the complete distributed source/dependency set remains GPL-3.0 compliant. The separate `sourcehold/Sourcehold` engine has an MIT license; that does not change the license of this separate map tooling repository.

This document contains factual format observations and evidence, not copied implementation code.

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
| 1014 | Array of 156-byte Tree records | SH1 corpus has 312,000-byte uncompressed section payloads (= 2,000 × 156 bytes) in all 63 maps | Strong structural match; field offsets/semantics still require SH1 validation |
| 1015 | Array of 1,168-byte Unit records | Upstream source explicitly comments that this class does **not** work for Stronghold, only SHC | **Not accepted as SH1 unit records** |
| 1016 | Array of fixed-size 820-byte stub records | Opaque fixed-size records; class is named `Stub1016` | Unknown |
| 1022 | Array of 14,836-byte PlayerData records | Player-like data structure with several annotated fields | SH1 field offsets and semantics require validation |
| 1023 | Key/value section; key named `TIME1`, marked incomplete | Some time-related DWORD mapping is proposed | Incomplete; not authoritative |
| 1017 and other registered IDs | Key/value, tile, or array section classes | Data shape depends on each class | Must be assessed individually; registry membership is not proof of SH1 support |

### Critical warning: Crusader-only object layouts

The upstream comments on `Section1013` (Building) and `Section1015` (Unit) explicitly state that those record layouts do not work for Stronghold 1 and are only for Stronghold Crusader. The local Stronghold 2001 corpus confirms that section IDs 1013 and 1015 do exist in all 63 original maps, but their uncompressed payload sizes (712,000 and 1,566,000 bytes) are not divisible by the Sourcehold Crusader record sizes (812 and 1,168 bytes). Thus the section IDs are present, while the proposed SHC record layouts demonstrably do not fit the SH1 payload lengths. These classes must not be used to decode Stronghold 1 buildings or units.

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
4. Extend the private fixture report across the 63-map Stronghold 2001 archive. The first local pass already confirms framing and directory structure for 63/63 maps and 2,385/2,385 compressed section decompressions with exact output sizes and internal CRC32. Keep copyrighted map bytes and extracted proprietary data out of public GitHub.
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


## Direct Stronghold 2001 fixture validation — 2026-12-05

A separate user-provided original archive was inspected locally (not committed):

- Archive: `Stronghold 2001.rar`
- Archive size: 91,185,404 bytes
- Archive SHA-256: `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95`
- Extracted actual MAP files: 63
- The original `Maps/mission0.map` extracted with SHA-256 `ab7fe991204080f7c24dd6188fe8f59f08e7f208e458ef0c84902c65c62674d4`, matching the previously recorded original/HD byte-identical inventory.

Independent local validation results (Python structural parser and PKWARE-DCL audit, not a run of the Xbox C target):

- MAP framing + directory structure: **63/63 PASS**; parser failures 0.
- Compressed sections: **2,385**.
- Private local integrity report JSON SHA-256: `c1f20c103952781638988b67e48ff0a8d685e438bc92815038e0aaa28d238a91` (report retained outside the public repository).
- PKWARE-DCL decompression, exact output-size checks and inner CRC32: **2,385/2,385 PASS**; failures 0.
- Distinct section IDs observed: **90**.
- Directory version metadata: 152 (2 maps), 154 (52), 155 (8), 158 (1).
- Section counts: 78–89; U4 payload sizes include 0, 4, 8 and 12 bytes.
- Sections 1001 and 1002: 160,800 bytes each = 80,400 16-bit values per map.
- Section 1003: 321,600 bytes = 80,400 32-bit values per map.
- Sections 1005 and 1006: 80,400 bytes each.
- Section 1008: raw/uncompressed 160,800-byte payload.
- Section 1013: 712,000-byte uncompressed payload in all 63 maps; this is not divisible by the upstream SHC Building record size of 812 bytes.
- Section 1014: 312,000-byte uncompressed payload in all 63 maps; this equals 2,000 × 156 bytes, a useful record-boundary hypothesis but not proof of field semantics.
- Section 1015: 1,566,000-byte uncompressed payload in all 63 maps; this is not divisible by the upstream SHC Unit record size of 1,168 bytes.

The 63-map original Stronghold corpus is distinct from the separate 115-map MAP audit bundle. Do not combine those corpora or inherit their provenance without a per-file source record.

### Numeric profiles from the 63 original maps

The same local decode pass profiled selected section values after successful decompression and CRC verification. These are aggregate value ranges/unique counts, not semantic assignments:

| Section | Element width | Aggregate min–max | Unique values across 63 maps | Safe conclusion |
|---|---:|---:|---:|---|
| 1001 | 16-bit | 0–65,535 | 11,748 | Not a direct 0–511 index into the 512-record `tile_land8.gm1`; packed/global identifiers remain possible |
| 1002 | 16-bit | 0–6,421 | 984 | Numeric domain only; no resource/terrain IDs assigned |
| 1003 | 32-bit | 0–2,684,388,352 | 105 | High-bit values make raw small integer building-ID interpretation unsafe |
| 1004 | 16-bit | 0–3,865 | 3,759 | Mostly zero; object meaning not assigned |
| 1005 | 8-bit | 0–254 | 242 | Byte layer; height/stair interpretation remains a hypothesis |
| 1006 | 8-bit | 0–255 | 175 | Byte layer; movement/flag interpretation remains a hypothesis |
| 1007 | 16-bit | 0–18,454 | 169 | Numeric profile only |
| 1008 | 16-bit raw | 0–32,767 | 32,768 | Full non-negative signed-15-bit range observed; random/texture meaning not established |
| 1036 | 16-bit | 0–62,416 | 454 | Numeric profile only |
| 1037 | 8-bit | 0–160 | 21 | Numeric profile only |

In particular, section 1001 cannot be treated as a direct per-tile index into the 512 entries of `tile_land8.gm1`: original-map values exceed 511. This disproves that simple lookup model, but does not disprove a packed value, a global GM1 registry ID, or a multi-stage lookup. No such alternative has been asserted without the original executable's registration/order evidence.


### Interpretation

The original Stronghold 2001 corpus now confirms that the 80,400-tile domain and several section widths are not merely Crusader-derived guesses. However, section names and value meanings remain unproven. The 1013/1015 length mismatch specifically confirms that the Sourcehold Crusader object layouts are incompatible with these original Stronghold section payloads. Section 1014's exact 2,000 × 156-byte division is only a structural clue; it does not certify the Sourcehold Tree field map.

The audit did not execute the Xbox C parser against these files, did not validate every raw section's semantics, and did not render the decoded terrain. Those remain separate acceptance steps.
