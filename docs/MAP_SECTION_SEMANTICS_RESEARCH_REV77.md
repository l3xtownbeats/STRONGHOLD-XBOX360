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

The original Stronghold 1 executable-side GM registration table has now been recovered from the pinned 28-volume installation archive. The measured table uses 80-byte records with a 64-byte filename field; the executable's GM1 picture counter has been reconstructed from the 180-file InstallShield GM1 corpus. The remaining lookup gate is to validate real MAP section-1001 values against this title-specific registry and the original MAP corpus.

Until real Stronghold 1 MAP samples confirm the section-1001 semantics:
- do not use the Crusader 1.41 layout as the Stronghold 1 table;
- do not index GM1 files alphabetically; use the recovered 80-byte executable registry;
- do not mask, clamp, or reinterpret out-of-range GFX values;
- keep the current synthetic tile demo clearly marked as diagnostic, not as the real map renderer.

## Result

The executable-side GM registration recovery gate is closed: the recovered Stronghold 1 table contains 190 records, 179 registered GM1 files, 11 null/tile-null placeholders, and 53,509 cumulative picture entries. The MAP-to-GM1 gate remains open until actual Stronghold 1 MAP section values are checked against these picture ranges. This does not claim that the real terrain renderer, buildings, vegetation, simulation, or campaign are complete.

## Executable-table extraction tool

A read-only scanner is included at `tools/research/extract_gm_picture_layout.py`. It now searches for the actual Stronghold 1 80-byte filename records (64-byte name field), uses case-insensitive GM1 filename matching, preserves `tile_null` and `null` placeholders, and reports unregistered corpus extras separately. It was run against the recovered `Stronghold.exe` (SHA-256 `28e538e3d0a116ac3637d1bb20abbc80d4577a66f7ce6812e4408c9dd5718459`) and the 180 GM1 files extracted from `data1.cab`: PASS, 190 records, 179 registered files, 53,509 pictures, no missing non-placeholder GM1. The synthetic fixture now exercises the 80-byte layout, null slots, case-insensitive matching, and a decoy occurrence. This executable-side result does not itself validate the MAP section format or real MAP GFX IDs.
