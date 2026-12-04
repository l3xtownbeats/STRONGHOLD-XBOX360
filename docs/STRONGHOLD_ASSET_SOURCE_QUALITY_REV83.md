# REV.83 — High-fidelity visual sources and ED map compatibility

**Verified:** 2026-12-04  
**Pinned source commit:** `71d3638a3cb9a9bb6657364efa9e4a65cb194aa9`  
**Metadata manifest:** `docs/data/STRONGHOLD_ED_MAP_COMPAT_AUDIT_REV83.json`

## Source integrity

All source volumes in the pinned public `ARHIVE/` directory were downloaded and checked against their Git blob SHA-1 and byte length:

| Source set | Volumes | Total bytes | Verified |
|---|---:|---:|---:|
| Original Stronghold installation | 28 | 697,230,395 | 28/28 |
| Definitive Edition reference assets | 32 | 802,117,477 | 32/32 |
| Original BINK video collection | 3 | 73,354,081 | 3/3 |

The archives remain at their original public paths. No archive was renamed, moved, hidden, or made private. No proprietary MAP, GM1, TGX, PNG, WebM, or BIK payload was added to the repository; only metadata, hashes, and audit results are recorded.

## Selected highest-quality visual sources

### Preserve original Stronghold 1 identity and gameplay art

- **Primary authentic main background:** `Stronghold - MAP + GM1/gfx/SH1_Back.tgx`, 1920×1200, 3,415,200 bytes, SHA-256 `9edc33c0dd0086c904ede608dcf4cfc87dfe000a8526f5750427862b43ce071a`. This original-title image remains the first-choice main background.
- Keep original Stronghold 1 frontend panels, controls, fonts, icons, cursors, GM1 terrain, buildings, and gameplay graphics. Do not replace these with Definitive Edition UI or sprites.
- The existing hybrid selector `tools/bake/hybrid_visual_sources.py` already pairs like-for-like splash, victory, and credits art and keeps ED-only campaign/siege backdrops separate.

### Use Definitive Edition artwork only for matching full-screen roles

| Role | Source | Native dimensions |
|---|---|---:|
| Startup splash | `Assets/GUI/Images/Splash.png` | 3840×2160 |
| Victory banquet | `Assets/GUI/Images/victory_banquet.png` | 3840×2160 |
| Victory military | `Assets/GUI/Images/victory_military_small.png` | 3840×2160 |
| Credits 1–4 | `Assets/GUI/Images/credits1.png` … `credits4.png` | 2082×1496 each |
| Campaign map | `Assets/GUI/Images/CampaignMap.png` | 3840×2160 |
| Siege trail map 1–2 | `Assets/GUI/Images/SiegeTrailMap.png`, `SiegeTrailMap2.png` | 3840×2160 each |

Splash, victory, and credits are same-role upgrades, not replacements for the original interface. CampaignMap and SiegeTrailMap images are ED-specific screens; they must only be used when the port has a matching campaign/siege screen, never as an unrelated Stronghold 1 menu background.

### Video quality and Xbox 360 compatibility

- ED `front_end_background.webm`: 3840×2160, VP8, 30 fps, 15.967 s. This is the best high-resolution menu-ambience source in the pinned reference set. The current XEX can use a **single extracted frame** baked to `frontend-background-720p.shbe`; it cannot play WebM.
- ED `intro.webm`: 2560×1168, VP8/Vorbis, 30 fps, 107.907 s. Keep as a high-quality reference source; no direct WebM playback is implemented.
- ED `victory_win_game.webm`: 2367×1080, VP8/Opus, 30 fps, 10.02 s. Same playback limitation.
- Original BINK set: 95 files successfully probed. Resolution distribution: 91×128×128, 3×640×292, 1×280×200. Original `intro.bik` is 640×292 at 30 fps for 107.9 s. BINK is the original game's media format, but BINK playback is not implemented in the current XEX.

**Selection rule:** use the original `SH1_Back.tgx` for the authentic main background; use the 4K ED full-screen art only for matching splash/victory/credits roles; use a verified frame from the 4K ED menu video as an optional static ambience background. Do not claim that moving video playback works.

## Definitive Edition map collection — compatibility results

The ED archive contains 173 MAP files. The production project parser and PKWARE-DCL section decoder were compiled with strict C17 flags and run against both the 63 original Stronghold 1 maps and all 173 ED maps.

| Check | Result |
|---|---:|
| ED MAP containers parsed | **173/173** |
| Container parse failures | **0** |
| Selected section decode records | **4,106** |
| Selected-section CRC passes | **4,106/4,106** |
| Byte-identical to original Stronghold 1 maps | **54** |
| New ED maps | **119** |
| New maps using only original Stronghold 1 section IDs | **9** |
| New maps containing ED-only section IDs | **110** |
| Original maps absent from the ED set | **9** |

The ED collection has 97 distinct section IDs. Eight IDs do not occur in the original 63-map corpus:

| ED-only section | Maps containing it |
|---:|---:|
| 1096 | 78 |
| 1099 | 110 |
| 1101 | 67 |
| 2013 | 73 |
| 2015 | 73 |
| 2016 | 73 |
| 2025 | 73 |
| 2099 | 73 |

The 4,106 CRC passes cover the section IDs selected by the current production audit (1001–1008, 1014, 1027, 1033, 1036, 1037, 1045, and 1084–1095). **They do not validate the eight ED-only sections.**

### Safest new map candidates

These nine new maps parse successfully and use only section IDs already present in the original Stronghold 1 corpus. They are the lowest-risk candidates for the next visual/gameplay compatibility pass:

1. `Mordred's Fortress.map`
2. `The four castles.map`
3. `Tower of London.map`
4. `Camelot.map`
5. `Edinburgh.map`
6. `Harlech.map`
7. `Haut-Koenigsbourg.map`
8. `Koblenz Stolzanfels.map`
9. `Tintagel.map`

The first three are the strongest castle/siege-themed candidates by name and section compatibility. This is a technical shortlist, not a claim that the maps have been visually played or accepted by the Xbox runtime.

### Explicit siege scenarios — defer direct deployment

The following named siege maps also parse and pass the selected-section CRC checks, but they contain ED-only section data:

- `Siege That Easy.map` and `Siege That Hard.map`: 96 sections each; include all eight ED-only IDs.
- `User Created Map - Castillo de Loarre Siege.map`
- `User Created Map - Fougeres Castle Siege.map`
- `User Created Map - Hohenzollern Siege.map`

The latter three include section 1099. These are high-priority reverse-engineering targets, not drop-in Stronghold 1 maps. The eight new section layouts and their semantics must be understood before runtime use.

## Reproduction

The source archives are pinned under `ARHIVE/` at the source commit above. After extracting the original and ED MAP directories locally, run the exact project inventory utility:

```sh
cc -std=c17 -O2 -Wall -Wextra -Werror -Ixbox360 \
  tools/research/map_section_inventory.c \
  xbox360/map_directory.c \
  xbox360/third_party/zlib_blast/blast.c \
  -o /tmp/map_section_inventory

/tmp/map_section_inventory /path/to/original/App_Executables/Maps > /tmp/sh1_maps.tsv
/tmp/map_section_inventory /path/to/ED/StreamingAssets/Maps > /tmp/ed_maps.tsv
```

Compare SHA-256 hashes of the top-level `*.map` files to identify exact byte matches. The ED archive was extracted with RAR5-capable UnRAR 6.21; the BINK files were probed with FFprobe. The complete metadata and source hashes are in the REV.83 JSON manifest.

## Acceptance boundary

- **Closed:** source volume identity checks; all 173 ED MAP container parses; 4,106 selected-section CRC checks; 54 exact original map matches; 9 new maps isolated without ED-only section IDs; HD visual/video source metadata.
- **Open:** semantic reverse engineering of ED-only sections; visual rendering and map-by-map gameplay testing; selecting the best frame from the 4K menu video; BINK/WebM playback implementation; Xbox 360 Freeboot hardware acceptance.
- No CI completion or physical-console test is claimed.
