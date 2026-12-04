# Native Russian text intake — Xbox 360

**Status:** first real source-backed UTF-16LE → UTF-8 → XSDK Cyrillic rendering path integrated into the native XEX. This is a localization vertical slice, not full-game Russian localization or a playable front-end.

## Authoritative source files

The original Stronghold 2001 installation is the primary source. Do not replace its Russian files with the English HD copies.

| Resource | Source bytes | SHA-256 | Verified content |
|---|---:|---|---|
| Original `data/sh.tex` | 205,026 | `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110` | 249 sections, 3,178 records, 2,825 Cyrillic records |
| Original `data/stronghold.mlb` | 56,454 | `3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114` | 359 physical records, 176 populated Russian strings, 4 zero padding bytes |

The corresponding Stronghold HD resources are English:
- HD `sh.tex`: 201,000 bytes, SHA-256 `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`, 0 Cyrillic records.
- HD `stronghold.mlb`: 86,206 bytes, SHA-256 `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401`, 209 English strings.

These hashes are source-intake metadata; the original proprietary files and extracted text dumps are not committed to this public repository.

## Native implementation

- `game/tex_reader.c`: indexes all 249 physical sections, validates offsets and UTF-16 surrogate pairs, records bounded string ranges, identifies Cyrillic and converts UTF-16LE to UTF-8.
- `game/locale_runtime.c`: takes ownership of the loaded original TEX buffer, retains the validated section/record index for the process lifetime, and provides allocation-free UTF-8 lookups by section/key. It is closed at title shutdown.
- `game/mlb_reader.c`: derives the physical record count from validated 18-byte record headers and UTF-16LE lengths. It does not mistake header value 1000 for a physical record count.
- `xbox360/asset_probe.c`: reads the original `game:/data/sh.tex` and `game:/data/stronghold.mlb` via the bounded Xbox `Nt*` whole-file reader (each limit is below 1 MiB), runs both parsers, counts Cyrillic records, and selects the named `T_MAIN_MENU[5]` Russian entry when present.
- `xbox360/main.c`: passes the actual localized text previews and separate UI/mission Cyrillic status to the XSDK UTF-8 text renderer. XSDK's pinned text API documents Cyrillic glyph coverage in its bundled public-domain 10x20 bitmap font.

The startup diagnostic now distinguishes:
- `RU UI`: validated Cyrillic strings in `sh.tex`;
- `RU MISSION`: validated Cyrillic strings in `stronghold.mlb`;
- `MENU`: the indexed Main Menu record preview;
- `MISSION`: a source-backed mission-description preview.

The source code reads bytes and decodes little-endian explicitly; no PowerPC host-endian cast is used.

## Verification

Fast Track adds strict C17 host tests for both physical readers and extends the existing asset-probe fixture to test Cyrillic UI and mission strings. The fixture uses synthetic test bytes only; it is not evidence that the private original files were staged in CI.

The private-source job is still conditional on the repository's pinned private source configuration. Until it mounts the original 205,026-byte Russian `sh.tex` and 56,454-byte Russian `stronghold.mlb`, a Xenia runtime result must not be labelled a Russian-source PASS. The diagnostic preview also does not prove the entire interface is localized.

## Remaining localization work

1. Bind the rest of the indexed `sh.tex` sections to the actual front-end, HUD, building panels, unit actions, help, campaign briefings, objectives, hints and mission progression.
2. Audit all `stronghold.mlb` records against mission IDs and display full mission descriptions at the correct game states.
3. Check text box clipping, Cyrillic font coverage, line wrapping, controller focus labels and all HUD states at 720p.
4. Add a Russian/English profile only after all original section/key mappings are verified. The default Russian profile must keep original Stronghold 2001 resources.
5. Validate the resulting full UI on Xenia, then on a physical Xbox 360 Freeboot/RGH console.

**Acceptance boundary:** this change wires actual source-backed Russian string previews into the native XEX diagnostic overlay. It does not yet establish complete Russian localization, complete campaign/gameplay functionality, physical-console acceptance, GOD packaging or v1.0 readiness.
