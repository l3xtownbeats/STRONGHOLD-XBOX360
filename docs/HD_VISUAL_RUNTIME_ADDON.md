# Optional HD visual resources — Xbox 360 runtime integration

**Status:** development add-on; not a v1.0 release dependency and not physical-console accepted.  
**Source archive:** `Stronghold HD.rar`  
**Archive size:** 102,000,652 bytes  
**Archive SHA-256:** `0307d70549c3dd84aa90d0dc28cf0d7536d77daa69d65dda016b1313845aa54e`

## Runtime integration

The XEX reads validated SHBE v1 RGBA8 images from `game:/data/bake/`. The optional image list is browseable:

- Default priority starts with `sh1-background-720p.shbe`.
- Press **B** to advance to the next available image.
- Press **LB+B** to move to the previous available image.
- The renderer probes files lazily and keeps one selected startup-art texture resident during normal frames. During a successful switch, the old and replacement textures briefly coexist so a failed replacement leaves the current image intact; the old texture is released after the already-completed GPU fence.
- Missing or invalid SHBE files are skipped; the XEX can boot with no optional HD files.

The full lookup order is:

1. `sh1-background-720p.shbe`
2. `startup-screen-hd.shbe`
3. `frontend-background-720p.shbe`
4. `frontend-main.shbe`
5. `frontend-loading-hd.shbe`
6. `frontend-main-alt-hd.shbe`
7. `victory-military-small-hd.shbe`
7. `interface-buttons-extra-atlas.shbe` (preview-only GM1 entries 88/89)
8. `victory-military-small-hd.shbe`
9. `victory-banquet-hd.shbe`
10. `startup-screen.shbe` (base fallback)
11. `logo1.shbe` (base fallback)

Existing **X** (MAP preview), **Y** (GM1 atlas), camera controls and no-HD fallback remain unchanged.

## Baked assets

Eight selected TGX images from `Stronghold HD/gfx/` were decoded offline using the same RLE semantics as `xbox360/tgx_decode.c`. The decoder was cross-checked against the recorded decoded-RGBA SHA-256 values for the previous six-image bake: all six matched exactly. The two additional images were decoded by that verified implementation.

All outputs are SHBE v1 RGBA8 at 1280×720 (3,686,424 bytes each). Resizing is Lanczos downscale-only; aspect ratio is preserved and the 0x101820 background fills letterbox regions. The raw TGX decoder is not linked into the Xbox runtime.

| Source TGX | Source dimensions | Runtime SHBE | Output SHA-256 |
|---|---:|---|---|
| `SH1_Back.tgx` | 1920×1200 | `sh1-background-720p.shbe` | `91200cc71abb193204d56d3e41a5069359efd20c54b6c4424406db642d41b749` |
| `startup screen.tgx` | 1024×768 | `startup-screen-hd.shbe` | `63cb628be8cf3bd52db0e01fd75d15e1d18324e42ef2f356205490e382a71569` |
| `briefing_screen_background.tgx` | 1024×768 | `frontend-background-720p.shbe` | `dacb0de79adf1275361bdf0c79cde2b5a5aafe0112602277e2c311825392cecb` |
| `frontend_main2.tgx` | 1024×768 | `frontend-main.shbe` | `4bd76a806343e47140f2661aa5bf68a01f8d1d53474013b52213f5d8178f7ab9` |
| `frontend_loading.tgx` | 1024×768 | `frontend-loading-hd.shbe` | `32dbba701c798622725c271ef93384b8bd1e758497c978cc885cb94efaac9479` |
| `frontend_main.tgx` | 1024×768 | `frontend-main-alt-hd.shbe` | `78c681a510a1b26734d52e781ff114e083962eddae53c56741289519e51ff910` |
| `victory_military_small.tgx` | 1024×768 | `victory-military-small-hd.shbe` | `e20e311ed65ef48298945b9ec63a879549f2541c0d57fbb6ec0c81367098eb07` |
| `victory_banquet.tgx` | 1024×768 | `victory-banquet-hd.shbe` | `08cf6923f319fcab894c98d3f7eb1a79cbfc0d6ddbba5c19f4afc28ff0307256` |

### Terrain tile status

The selected `gm/tile_land8.gm1` from this HD archive has SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`, matching the project's existing G3-locked terrain atlas input. It is therefore not a new HD terrain replacement. This add-on deliberately does not claim higher-resolution terrain tiles or change the established terrain atlas.

### Additional GM1 interface entries

The archive's `gm/interface_buttons.gm1` is a TYPE_INTERFACE GM1 with 90 entries. Entries 88 and 89 each decode to 91×91 RGBA images. Their exact decoded pixel hashes are recorded in the private manifest:

- Entry 88: `89c71c954a65d80ba9b4ec8c5ed00953ed470ddf0807976d80637f2e4c6f87f5`
- Entry 89: `1cf19d8dff79f5daf6354746768c97aacb64066f355f8b86e0b17cf7bc80b7d2`

The GM1 source SHA-256 is `98fb83fa515868ff8db0edec5eda1eb56196dd67e914f64cda03a25e8619e8de`; the converted SHBE atlas SHA-256 is `2acbb359f0cfac4ebca4c5ac534205f22020b440bd04abcb2ae6ebb397ee7463` (CRC32 `7e299b69`). The two images are packed side-by-side into `interface-buttons-extra-atlas.shbe` (183×91, 66,636 bytes), preserving source pixels with a one-pixel transparent gutter. This is a **preview-only atlas**. The exact UI action, placement, state mapping and draw-order use of these entries have not been proven; they do not replace original `interface_buttons.gm1` or wire a menu command.

The private add-on manifest records source hashes, decoded RGBA hashes, dimensions, output hashes and CRC32 values. Runtime validates the SHBE signature, version, dimensions, payload length and CRC32 before GPU upload.

## Installation

Extract the add-on's `data/bake/` directory into the title root:

```
Hdd1:\\Games\\Stronghold360\\data\\bake\\sh1-background-720p.shbe
Hdd1:\\Games\\Stronghold360\\data\\bake\\frontend-loading-hd.shbe
...
```

Do not overwrite `data/gm/`, `data/gfx/`, `data/gfx8/` or `data/maps/`. This add-on supplies converted artwork only; it does not replace original game resources.

## Scope and limits

The images are static artwork samples in the current diagnostic renderer. This does **not** provide an interactive front-end, campaign menu, mission-state presentation, victory/defeat event wiring, an HD terrain/sprite overlay, or a proven MAP-to-GM1 resource lookup. The menu-looking image is not a working menu. The victory pictures are not connected to mission outcome state.

The private source archive and proprietary artwork are not committed to the public repository or its public release artifacts. Keep the generated add-on private and user-local. Production HD overlay activation remains gated by the project's GOD and physical-console acceptance criteria.
