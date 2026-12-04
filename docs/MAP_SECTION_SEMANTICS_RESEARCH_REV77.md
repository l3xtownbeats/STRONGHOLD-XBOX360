# REV.77 — MAP section semantics and native terrain-rendering research

**Status:** high-value cross-title reverse-engineering reference; not yet accepted as a Stronghold 1.0 resource-layout specification.

## Independent reference examined

Repository: `Schlossgespensty/AI-Toolkit`, commit `53fc846599d9ac7db1203b877264b2847a2d3f12`, files:
- `src/node/game-map.js`
- `src/node/gm1.js`
- `src-tauri/src/game/maps.rs`
- `src-tauri/src/game/gm1.rs`
- `config/map-picture-layout.json`

This implementation targets **Stronghold Crusader / Crusader Extreme**, not the original Stronghold 1 executable. Its MAP section IDs and GM1 decoding are a strong engine-family reference, but Crusader-specific executable addresses, picture counts, and ordering must not be copied blindly into this port.

## Section semantics found in the Crusader reference

| MAP section | Reference meaning | Reference element size |
|---|---|---:|
| 1001 | GFX layer — 1-based picture number per map tile | 2 bytes |
| 1002 | PillarGFXLayer — cliff/vertical-edge picture ID | 2 bytes |
| 1003 | Logic layer — terrain/building flags | 4 bytes |
| 1004 | OrganismLayer — vegetation/rock occupancy | 2 bytes |
| 1005 | HeightLayer — terrain elevation | 1 byte |
| 1007 | Additional map/misc layer used in terrain rules | 2 bytes |
| 1014 | LandscapeState tree records | 156 bytes per record |
| 1037 | Additional byte flags used in sea/terrain classification | 1 byte |

The same reference describes a 400×400 diamond map containing 80,400 valid tiles. Its row-to-linear-index formula matches the 80,400-element geometry already represented by this port's map-grid invariants. The section semantics still require confirmation against original Stronghold 1 samples before being treated as final.

## Critical GFX-to-GM1 lookup rule

The reference resolves section 1001 values as **1-based global picture IDs**:
1. Subtract one from the stored MAP value.
2. Walk the GM1 file registration table in the exact executable-defined order.
3. Each GM1 file contributes its entry count to the running picture counter.
4. The resulting file and zero-based entry index identify the TYPE_TILE image.

This explains why a MAP section-1001 value is not a direct index into `tile_land8.gm1`, and why filesystem alphabetical order or a guessed GM1 list is invalid.

The Crusader reference obtains its file registration names from `Stronghold Crusader.exe` at virtual address `0x00B601C0`, using 1,000-byte slots. Its saved-map layout is tied to Crusader 1.41 (the config records executable SHA-256 `0d3d0d0be90a41d0c07d02cb41e6edc3e399288d16039db5b666392660fbda34`) and explicitly documents a special compatibility adjustment beginning at GM slot 150. **Neither this VA nor that table is accepted for Stronghold 1.0.**

## GM1 terrain rendering implications

- TYPE_TILE records begin with a 512-byte 30×16 RGB555 diamond.
- The upper overlay is TGX RLE data following that 512-byte prefix.
- The reference applies a 14-pixel X offset when the entry direction is 3.
- Entry `tileOffsetY` is used as the vertical lift of the upper overlay.
- The reference draws cliff pillars from section 1002 only where the height layer indicates a vertical step; it uses the height layer and cliff-strip metadata rather than treating the map as a flat diamond grid.
- Organism IDs in section 1004 are resolved through tree records in section 1014; the reference treats zero as empty, IDs 1–1999 as tree-record references, and values from 2000 onward as rock occupancy. This range is also Crusader-derived and must be checked on Stronghold 1 maps.

## Port decision

The next correct implementation step is to recover the **original Stronghold 1 executable's** GM registration table from the protected 28-volume installation archive, generate a title-specific GM picture-layout manifest, and validate every nonzero section-1001 value against actual TYPE_TILE files and entry counts across the MAP corpus.

Until that executable-side order is recovered:
- do not use the Crusader 1.41 layout as the Stronghold 1 table;
- do not index GM1 files alphabetically;
- do not mask, clamp, or reinterpret out-of-range GFX values;
- keep the current synthetic tile demo clearly marked as diagnostic, not as the real map renderer.

## Result

This research narrows the MAP-to-GM1 blocker from an unknown mapping problem to a specific, testable requirement: **extract the original Stronghold 1 GM registration table and implement its cumulative picture counter**. It does not claim that the real terrain renderer, buildings, vegetation, simulation, or campaign are complete.

## Executable-table extraction tool

A read-only scanner is now included at `tools/research/extract_gm_picture_layout.py`. It searches the supplied Stronghold executable for repeated 1,000-byte filename slots using the actual local GM1 filenames as anchors, rather than assuming Crusader's `0x00B601C0` virtual address. It then builds cumulative picture ranges from the recovered order and the actual GM1 header counts. The synthetic fixture in `tools/tests/test_extract_gm_picture_layout.py` passes locally. The scanner must still be run against the original Stronghold 1 executable before its output can be accepted as the title's authoritative layout.
