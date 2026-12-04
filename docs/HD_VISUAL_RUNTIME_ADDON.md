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
7. `interface-buttons-extra-atlas.shbe` (preview-only GM1 entries 88/89)
8. `victory-military-small-hd.shbe`
9. `victory-banquet-hd.shbe`
10. `de-campaign-map-1080p.shbe`
11. `de-siege-trail-map-1080p.shbe`
12. `de-siege-trail-map2-1080p.shbe`
13. `de-victory-military-small-1080p.shbe`
14. `de-victory-banquet-1080p.shbe`
15. `de-firefly-logo-1080p.shbe`
16. `de-stronghold-sh-logo-720p.shbe` (classic Stronghold logo, source-native 1280×404)
17. `startup-screen.shbe` (base fallback)
18. `logo1.shbe` (base fallback)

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

### High-resolution Stronghold DE source images

The DE archive contains six full-screen static images at **3840×2160**. These are the preferred high-quality sources for optional splash/visual previews; older 1280×720 derivatives of the same DE images were dropped from the updated add-on. Each 4K PNG is downscaled exactly 2:1 with Lanczos to **1920×1080** (no upscaling, no aspect-ratio change). Embedded ICC profiles are converted to sRGB; sources without an embedded profile are treated as sRGB. Source alpha, where present, is composited onto the renderer's existing `#101820` clear colour.

Every 1080p SHBE is **8,294,424 bytes**, below the current XEX whole-file limit of 8 MiB (`8,388,608` bytes). The 4K originals are never modified or copied over game files.

| Stronghold DE source PNG | Source SHA-256 | Runtime SHBE | SHBE SHA-256 | CRC32 |
|---|---|---|---|---|
| `CampaignMap.png` | `f745e65aa3b323b8339d9902efb5523c748c7bb94b68c5f64bcf72878f7358c5` | `de-campaign-map-1080p.shbe` | `5ef92d32288b7c4344dcfc4a48a2700739f29f74771bbee3923452cf0019d14e` | `5203b8fb` |
| `SiegeTrailMap.png` | `132db1140f38ce9492aaaec4f0923d50d57e7662960bc98d2daadb40442248bc` | `de-siege-trail-map-1080p.shbe` | `25cdca26f808705aa2af8844ef998987ef37944f50c460038b86848d54a02a83` | `e7114380` |
| `SiegeTrailMap2.png` | `c72f0388820a456182b5628aded2953638261aca500edb91e6477f85cd0daa18` | `de-siege-trail-map2-1080p.shbe` | `1b521a6881d4ca3586b1fb8c6b92d401f3f87ef19bc6fe0daa72768b00093398` | `0aba0925` |
| `victory_military_small.png` | `08d9c1d595074ecd6ad89892908fea5027e90facd682c49216002686e3089ad5` | `de-victory-military-small-1080p.shbe` | `f2d3d05772957391741ba0a0b9f332339d3521eb409432255e78911e22172b14` | `7446707e` |
| `victory_banquet.png` | `aba45af21d3b610b65f47295223e2e5bb3feb8eb5c3517a876bd8a79499fbff8` | `de-victory-banquet-1080p.shbe` | `551872689fb9629100832b1841a16eebce8ffbbc3118333442023e2295b6878f` | `f5bee4f6` |
| `logo1.png` (Firefly splash) | `258b4a4e01b2d9a7a385ccf995636e906d0953c9273f52ca4c385dd7489b16e4` | `de-firefly-logo-1080p.shbe` | `745a69821ec32a9c803640b6ece09f8b84c29bd66f225dbcd3eb715a318ffba7` | `84dd159e` |

The matching Stronghold 2001 wordmark is available as `StrongholdSH_Logo.png` (1280×404 RGBA). Its preview is kept at source-native resolution inside a 1280×720 canvas as `de-stronghold-sh-logo-720p.shbe`; it is not upscaled. The DE-specific logo containing the “Definitive Edition” branding is intentionally excluded from the classic Stronghold runtime cycle.

The classic `StrongholdSH_Logo.png` is retained separately as a 1280×404 RGBA source-native logo in a 1280×720 preview frame. It is not upscaled. The `StrongholdDE_Logo.png` with “Definitive Edition” branding is intentionally excluded from the classic Stronghold cycle. The lower-resolution DE 720p duplicates of the six 4K full-screen images were removed from V5 in favour of the 1920×1080 derivatives.

The images are **static visual previews**, not decoded game video, interactive campaign-map layers, or exact substitutions for the legacy 2001 backgrounds. Metadata inventory of the three available source archives (`Stronghold 2001.rar`, `Stronghold HD.rar`, `Stronghold DE.rar`) found no BIK/BK2/SMK/AVI/MP4/WMV/MOV/MKV/WEBM/MPG/MPEG/M4V video files. The eight GIF files in the HD archive are all single-frame still images; the original archive's 53 WAV files are audio, not video. The DE archive's 405 HTML pages and 212 PNG files are separate reference material; no sprite-sheet PNG is injected into the runtime as an atlas without its frame/UV metadata.

All three RAR archives and their volumes are immutable source inputs. They remain in their existing shared source location and must not be deleted, moved, renamed, rewritten, recompressed or overwritten. The port uses them only for read-only inventory, checksums, extraction to separate working directories and cross-archive comparison.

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
