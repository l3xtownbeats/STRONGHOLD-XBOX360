# REV.81 — Original MAP GFX asset usage by GM1 data type

**Verified:** 2026-12-04  
**Source commit:** 71d3638a3cb9a9bb6657364efa9e4a65cb194aa9  
**Executable SHA-256:** 28e538e3d0a116ac3637d1bb20abbc80d4577a66f7ce6812e4408c9dd5718459

## Finding

The original MAP section 1001 picture IDs do **not** address only TYPE_TILE terrain graphics. Resolving all ordinary picture IDs through the recovered executable GM1 registry shows that the 63 original maps reference **44 distinct GM1 files across five data types**.

This matters for the renderer: after resolving the global picture ID to its executable-ordered GM1 slot and entry, runtime code must dispatch by the target GM1 file's data type. Treating every section-1001 ID as a 30×16 ground diamond would misinterpret animation frames, sprites, and other image resources.

## Reference distribution

| GM1 data type | Meaning in the current format model | Distinct referenced files | Picture references |
|---:|---|---:|---:|
| 3 | TYPE_TILE / diamond tiles and multipart TGX collections | 15 | **4,905,375** |
| 2 | Animation images | 15 | 140,790 |
| 5 | Uncompressed 16-bit images with seven-row header padding | 2 | 13,374 |
| 6 | Constant-size TGX images | 9 | 5,374 |
| 1 | Interface/TGX images | 3 | 186 |
| **Total** | | **44** | **5,065,099** |

The source MAP corpus contains 5,065,101 nonzero section-1001 values, including the two unresolved 0xFFFF candidates. After excluding those two candidates, **5,065,099 ordinary picture references** resolve successfully. There are also 99 zero values.

The 15 TYPE_TILE files account for the overwhelming majority of map picture references, but the other 29 files are real and must not be discarded.

## Asset-level inventory

The metadata-only JSON includes, for every referenced GM1 file:
- executable registry slot;
- exact original filename and data type;
- original entry count;
- number of maps that reference the file;
- total section-1001 picture references across all maps;
- source byte length and SHA-256.

See docs/data/STRONGHOLD1_MAP_GFX_ASSET_USAGE_REV81.json.

## Reproducible audit

The audit is implemented in:
- tools/research/audit_map_gfx_asset_usage.py
- tools/research/map_gfx_asset_usage.c

It compiles the project's MAP container parser, PKWARE-DCL decompressor and production GM1 registry resolver with strict C17 warnings. It reads the 63 original MAP files and the 180 original GM1 files locally, checks every registry entry count against the actual GM1 header, and aggregates references by executable slot. It verifies the aggregate against the committed MAP audit manifest.

Command:

    python3 tools/research/audit_map_gfx_asset_usage.py --maps-dir /path/to/App_Executables/Maps --gm-dir /path/to/App_Executables/gm --registry-json docs/data/STRONGHOLD1_GM_REGISTRY_REV77.json --map-audit-json docs/data/STRONGHOLD1_MAP_GFX_AUDIT_REV79.json --repo-root . --output /tmp/stronghold1-map-gfx-asset-usage.json

Result: **PASS**, 63 maps, 44 referenced GM1 assets, 5,065,099 resolved ordinary picture references, zero unresolved non-0xFFFF IDs.

## Renderer implications

1. Keep the recovered executable GM1 registration order as the only global picture-ID address space.
2. Resolve a MAP picture ID to both GM1 slot and zero-based entry index.
3. Dispatch by GM1 data type:
   - type 3: decode the 30×16 RGB555 diamond and its multipart TGX collection;
   - type 5: decode uncompressed RGB555 using header.height - 7;
   - types 1, 2 and 6: use the appropriate TGX/palette path.
4. Preserve the two 0xFFFF values as unresolved candidates until their engine semantics are proven.
5. Do not equate section 1001 with the ground-only tile layer. Other MAP sections still require their own semantic validation.

This closes the asset-usage inventory gate, not the full terrain renderer. Visual comparison, map-layer composition, buildings, units, simulation, campaign and Freeboot hardware acceptance remain open. No original commercial asset payload is committed.
