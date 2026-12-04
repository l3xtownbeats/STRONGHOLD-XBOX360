# Optional HD visual resources — Xbox 360 runtime integration

**Status:** development add-on; not a v1.0 release dependency and not physical-console accepted.  
**Source archive:** `Stronghold HD.rar`  
**Archive size:** 102,000,652 bytes  
**Archive SHA-256:** `0307d70549c3dd84aa90d0dc28cf0d7536d77daa69d65dda016b1313845aa54e`

## What is connected

The retail XEX already reads validated SHBE v1 RGBA8 images from `game:/data/bake/`. This revision makes the existing artwork slot browseable instead of always loading only the first valid file:

- Default priority starts with `sh1-background-720p.shbe`.
- Press **B** to advance to the next available baked image.
- Press **LB+B** to move to the previous available baked image.
- The previous image texture is released only after the GPU fence has completed; the loader keeps one startup-art texture resident and does not preload every screen.

The complete optional search order is:

1. `sh1-background-720p.shbe`
2. `startup-screen-hd.shbe`
3. `frontend-background-720p.shbe`
4. `frontend-main.shbe`
5. `victory-military-small-hd.shbe`
6. `victory-banquet-hd.shbe`
7. `startup-screen.shbe` (fallback)
8. `logo1.shbe` (fallback)

Existing **X** (MAP preview), **Y** (GM1 atlas), camera controls and base fallback behavior remain unchanged.

## Baked assets

Six selected TGX files from `Stronghold HD/gfx/` were decoded with the repository's TGX RLE semantics and converted offline to SHBE v1 RGBA8. All outputs are 1280×720; scaling is downscale-only, aspect ratio is preserved, and 0x101820 letterbox pixels are added where needed. No raw TGX decoder is linked into the Xbox runtime.

| Source TGX | Source dimensions | Runtime SHBE | Output SHA-256 |
|---|---:|---|---|
| `SH1_Back.tgx` | 1920×1200 | `sh1-background-720p.shbe` | `91200cc71abb193204d56d3e41a5069359efd20c54b6c4424406db642d41b749` |
| `startup screen.tgx` | 1024×768 | `startup-screen-hd.shbe` | `63cb628be8cf3bd52db0e01fd75d15e1d18324e42ef2f356205490e382a71569` |
| `briefing_screen_background.tgx` | 1024×768 | `frontend-background-720p.shbe` | `dacb0de79adf1275361bdf0c79cde2b5a5aafe0112602277e2c311825392cecb` |
| `frontend_main2.tgx` | 1024×768 | `frontend-main.shbe` | `4bd76a806343e47140f2661aa5bf68a01f8d1d53474013b52213f5d8178f7ab9` |
| `victory_military_small.tgx` | 1024×768 | `victory-military-small-hd.shbe` | `e20e311ed65ef48298945b9ec63a879549f2541c0d57fbb6ec0c81367098eb07` |
| `victory_banquet.tgx` | 1024×768 | `victory-banquet-hd.shbe` | `08cf6923f319fcab894c98d3f7eb1a79cbfc0d6ddbba5c19f4afc28ff0307256` |

Every SHBE is 3,686,424 bytes, below the runtime 8 MiB file-read limit. The pack's manifest records source hashes, decoded RGBA hashes, dimensions, output hashes and CRC32 values. Runtime validates SHBE header, dimensions, byte count and CRC32 before GPU upload.

## Installation

Extract the private add-on's `data/bake/` folder into the title root so the final paths are:

```
Hdd1:\\Games\\Stronghold360\\data\\bake\\sh1-background-720p.shbe
Hdd1:\\Games\\Stronghold360\\data\\bake\\startup-screen-hd.shbe
...
```

Do not overwrite `data/gm/`, `data/gfx/`, `data/gfx8/` or `data/maps/`. The add-on does not replace original game resources.

## Scope and limitations

This is a static HD-art selection path in the current diagnostic renderer. It does **not** implement an interactive front-end, campaign menu, victory/defeat state flow, in-game HD sprite/terrain overlay, or semantic MAP-to-GM1 selection. The two victory images are viewable artwork samples, not wired to mission outcome events. The base XEX remains bootable when every optional SHBE is absent.

The source archive and derived proprietary artwork are not committed to this public repository or its public release artifacts. Keep the generated add-on as a private, user-local installation. Full production HD overlay activation remains subject to the project's GOD and hardware acceptance gates.
