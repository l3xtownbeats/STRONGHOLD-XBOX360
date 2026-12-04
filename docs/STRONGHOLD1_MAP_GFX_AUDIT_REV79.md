# REV.79 — Original Stronghold 1 MAP GFX-to-GM1 validation

**Verified:** 2026-12-04  
**Source commit:** `71d3638a3cb9a9bb6657364efa9e4a65cb194aa9`  
**Executable SHA-256:** `28e538e3d0a116ac3637d1bb20abbc80d4577a66f7ce6812e4408c9dd5718459`  
**GM1 registry:** [190-slot executable-derived manifest](data/STRONGHOLD1_GM_REGISTRY_REV77.json)

## Scope and method

This pass uses all 63 original `.map` files extracted from the original Stronghold InstallShield payload under `App_Executables/Maps`. The 28 source RAR5 volumes were downloaded from the pinned public commit and every volume's byte length and Git blob SHA-1 was verified.

The repeatable audit is implemented in `tools/research/audit_map_gfx_registry.py` and `tools/research/map_gfx_registry_audit.c`. The Python driver generates a temporary C fixture from the committed 190-slot registry JSON, compiles the project's parser/decompressor and resolver with strict C17 warnings, then scans each MAP. Example invocation from a repository checkout:

```sh
python3 tools/research/audit_map_gfx_registry.py \\
  --maps-dir /path/to/App_Executables/Maps \\
  --registry-json docs/data/STRONGHOLD1_GM_REGISTRY_REV77.json \\
  --repo-root . \\
  --output /tmp/stronghold1-map-gfx-audit.json
```

The parser and decompressor were compiled from the current project sources:
- `xbox360/map_directory.c`
- `xbox360/third_party/zlib_blast/blast.c`

The audit decoded MAP section **1001** with the project's `stronghold_map_container_parse` and `stronghold_map_directory_decode_section`, then resolved each nonzero value using the project's production `stronghold_gm1_picture_registry_build` and `stronghold_gm1_picture_registry_resolve` implementation, populated from the 190-record Stronghold 1 executable-derived registry. No alphabetical ordering, masking, clamping, or substituted Crusader table was used.

## Results

| Check | Result |
|---|---:|
| Original MAP files | **63** |
| Total MAP file bytes | 38,598,761 |
| MAP containers parsed | 63/63 |
| Section 1001 present | 63/63 |
| Section 1001 decoded size | 160,800 bytes per map |
| 16-bit GFX values per map | 80,400 |
| Section 1001 decompression CRC checks | 63/63 passed |
| Total section 1001 values | 5,065,101 |
| Zero values | 99 |
| Values resolved through Stronghold 1 GM1 registry | **5,065,099** |
| `0xFFFF` candidates also marked at the same index in section 1033 | **2/2** |
| Unresolved non-`0xFFFF` values | **0** |
| Highest resolved 1-based picture ID | **53,132** |
| Registry picture entries available | 53,509 |

Every nonzero GFX ID except the two explicit `0xFFFF` values resolved to an actual registered GM1 slot and a zero-based entry index within that slot's declared entry count. The maximum ordinary picture ID, 53,132, is within the 53,509-picture registry.

## Two unresolved 0xFFFF values

Exactly two section-1001 values are `0xFFFF`:

| MAP | Serialized tile index | SHA-256 |
|---|---:|---|
| `mission9.map` | 241 | `e3f53981785ec25451c4e4c86da98cfdab59094f677a113766c0cd5f1f3ce9cb` |
| `mission20.map` | 241 | `cd76a9ed8c82e88c188ad92f4af2d6c1dbc55f1c5d6c57f83bbc0a23fa314441` |

Both maps also contain `0xFFFF` in section 1033 at the same serialized tile index; the committed repeatable utility now decodes section 1033 and verifies this match for both occurrences. Neighboring values and other decoded layers were inspected. This is strong evidence of a deliberately encoded exceptional marker, but its exact game-engine meaning has **not** yet been proven from executable behavior or a definitive Stronghold 1 format specification.

Therefore the audit reports these two values as **unresolved sentinel candidates**. They are not passed to the picture resolver and are not treated as valid picture IDs. The runtime resolver remains strict and unchanged.

## Per-file manifest

The complete metadata-only report, including each MAP's SHA-256, byte length, GFX counts, maximum valid ID, unique-ID count, number of registry slots used, CRC result and exception count, is stored in:

`docs/data/STRONGHOLD1_MAP_GFX_AUDIT_REV79.json`

No original MAP files, executable, GM1 graphics or other proprietary game payloads were added to GitHub. The public source archives in `ARHIVE` remain untouched and public.

## Section-1001 asset-type distribution (REV.81 follow-up)

A per-slot aggregation across all 63 maps found **44 distinct referenced GM1 files** across five data types. Section 1001 is therefore a global picture-ID layer, not a terrain-only TYPE_TILE index.

| Data type | Referenced files | Picture references |
|---:|---:|---:|
| 3 — TYPE_TILE | 15 | 4,905,375 |
| 2 — animation | 15 | 140,790 |
| 5 — uncompressed, seven-row header padding | 2 | 13,374 |
| 6 — constant-size TGX | 9 | 5,374 |
| 1 — interface/TGX | 3 | 186 |
| **Total** | **44** | **5,065,099** |

The per-file usage counts, map counts, hashes and embedded data types are preserved in [the REV.81 asset-use manifest](data/STRONGHOLD1_MAP_GFX_ASSET_USAGE_REV81.json). Reproduction is provided by `tools/research/audit_map_gfx_asset_usage.py` and `tools/research/map_gfx_asset_usage.c`.

Renderer implication: resolve the global picture ID first, then dispatch by the target GM1 file's data type. Do not treat every section-1001 value as a ground diamond.

## Acceptance boundary

**Closed for this corpus:** structural parsing of the 63 original MAP containers, section-1001 decoding/CRC, and resolution of all 5,065,099 ordinary nonzero GFX IDs against the recovered Stronghold 1 GM1 registry.

**Still open:** establish the exact semantics of the two `0xFFFF` values; validate other MAP sections and their runtime semantics; implement and visually compare the real terrain renderer; implement buildings, units, simulation and campaign; run GitHub Actions and test on Xbox 360 Freeboot hardware.

This is a strong data-integrity milestone, not a claim that the game port is complete or console-tested.
