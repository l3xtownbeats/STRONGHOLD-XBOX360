# Stronghold Xbox 360 — development journal

**Product target:** STRONGHOLD HD — native Xbox 360 Stronghold (2001) with high-quality gameplay assets, complete gameplay and Russian localization.
**Release acceptance:** physical FreeBoot/RGH/JTAG hardware; diagnostic builds and Xenia preview are not final acceptance.

## 2026-12-05 — HD resolution preference

The preferred display target is **1920×1080 progressive (1080p)**, ideally at 60 FPS. The current pinned XSDK renderer outputs a 1280×720 Xenos frame and scales it to the configured progressive output. This must be called 720p internal / 1080p output, not native 1080p rendering.

The XSDK presentation code was inspected at pinned revision 7ae10f3d8425e2d5088ecf0523ffcb49f3ec565c:
- XSDK_DISPLAY_720P uses a 1280×720 front buffer and plans the hardware scaler to VdQueryVideoMode output dimensions.
- XSDK_DISPLAY_KERNEL uses the kernel's current viewport/framebuffer, which was 640×480 in the tested configuration.
- There is no dedicated 1920×1080 XSDK render mode in this pinned API.

A native 1080p framebuffer is a research/implementation task. A 1920×1080 RGBA8 frame is 8,294,400 bytes before extra buffers, render targets and alignment; memory/eDRAM and GPU timings must be measured before committing to it. The quality spec now records 1080p output as preferred, native 1080p rendering as an aim, and the current 720p internal path as the fallback until tested.

## 2026-12-05 — HD source packages inspected

Verified local ZIP hashes and integrity:

| Package | Bytes | SHA-256 | ZIP |
|---|---:|---|---|
| HD Visual Add-on V5 | 54,771,477 | 27528b34b5983f11a5342f117d98d42f7c610ab3a32f738dc62fb119684de282 | 41 entries, CRC PASS |
| WinterMod11 Add-on | 3,059,651 | a48f3d96fe908b7b8ff2546ba11a6f21ff01687d44e630b180624ac112c77c2e | 10 entries, CRC PASS |
| WinterMod11 GM1 Catalog | 2,210,543 | 5ebf745ac05d1df013354344b4986ab1126475d959f29f1dc9d87bde82e96949 | 18 entries, CRC PASS |
| WinterMod11 Integration Kit | 5,271,690 | 6c5fc81e4b0757d06d8c5de3f164c04fe9e07d174b6cc2ac4383d18f08a04791 | 29 entries, CRC PASS |

V5 contains 16 SHBE images. Six DE source PNGs are 3840×2160, converted to sRGB as needed and downscaled exactly 2:1 to 1920×1080. The 1080p SHBE containers are 8,294,424 bytes each, just below the existing 8 MiB read limit. They are static campaign/siege maps, logos and victory art; they do not update terrain/building/unit sprites or game logic.

WinterMod11 add-on contains one ready gameplay-related prepared resource: data/bake/tile_land8-atlas.shbe (1,179,672 bytes), alongside optional static frontend/loading images and audit files. The GM1 catalog lists 17 TYPE_TILE candidates with matching data type and record counts but changed headers. The catalog archive contains previews/JSON metadata, not raw GM1 payloads. The integration kit must not be treated as a complete HD game asset set. The preview contact sheets contain visible marker-like smiley symbols on some entries; affected groups need source review rather than automatic inclusion.

WinterMod11's change audit records 64 changed existing resources plus two new TGX files. The state report explicitly excludes 54 other changed GM1s and 7 changed TGX files from the live payload because renderer paths and end-to-end tests are missing. Keep every candidate separate from base data/gm/ until raw payloads, source hashes, headers, frame/collection metadata and live-scene integration are verified.

Original-vs-HD audit remains decisive: only 1 of 180 common main GM1 files differs (the UI button atlas); 179/180 are byte-identical. Therefore the Stronghold HD archive does not by itself provide a broad higher-resolution gameplay-art replacement set.

## 2026-12-05 — native SHLC Russian catalogue reader

Main's localization toolchain compiles the SHA-bound Russian sh.tex source catalog into SHLC v1, but before this branch the native XEX did not read that format. A separate feature branch integration/shlc-native-reader adds:

- game/locale_catalog.c/.h: bounds-checked SHLC v1 reader; explicit big-endian field reads, CRC-32 validation, sorted-key validation, contiguous payload offsets, strict UTF-8 and binary-search lookup. No host-endian casts or dynamic allocations in the parser.
- game/tests/test_locale_catalog.c: Russian string lookup fixture plus invalid header/version/CRC, duplicate-key, overlap and UTF-8 cases.
- Native XEX loads optional game:/data/bake/locale-ru.shlc (max 8 MiB), validates it, logs entry count and retains it for runtime lookup.
- Fast Track compiles and runs the C host test before XEX build; CMake links the reader into the native targets; runtime-contract test asserts the integration.

This reader currently validates and exposes the catalog API; complete in-game menu/HUD lookup and glyph rendering are not yet implemented. The source extractor labels its current translation data as curated placeholders until every English-only source entry is translated and reviewed. Do not claim full Russian coverage from the catalog's structural coverage alone.

## HD production queue

1. Finish terrain/map semantics: resolve MAP tile/object data to proven GM1 collections and transitions using original SH1 maps and controlled paired edits.
2. Establish the production sprite catalogue: terrain, water, roads, cliffs, trees, stone, buildings, working states, units, animations and effects; all with source/target hashes and per-frame metadata.
3. Obtain raw WinterMod11 candidate GM1 files and any intended HD sprite source archives. Validate against original headers, record counts, offsets, group ordering, RLE and animation sequences before use.
4. Produce true HD sprite art at deliberate target resolutions; never advertise a 1080p splash or a 512×577 atlas as a full HD game world.
5. Integrate the native SHLC catalogue into actual menu/HUD/objective text lookups; complete Cyrillic font/glyph/layout coverage.
6. Connect economy, construction, production, worker jobs, unit orders, combat/siege, AI, objectives, save/load and campaign progression to the renderer/input loop.
7. Profile full scenes for 1080p output and, separately, native 1080p rendering feasibility; keep stable 720p internal fallback until measured.
8. Physical console test: 1080p progressive output mode, average/max frame times, 60 FPS target, memory/eDRAM high-water marks, controller operation and an 8-hour soak.

Archive protection and public-history cleanup remain deferred until release preparation, as agreed. No source archive was changed by this work.
## 2026-12-05 — Winter Mod v1.1 source discovery

Located the full author-published source repository `RazanCo/StrongholdHD-WinterMod`, pinned at `09c47a4a674b3d82d681e521fe81f3b9cc9d20ee`. Its LICENSE is MIT (Copyright 2025 RazanCo); the README credits the author for hand-made in-game textures using Krita. The upstream source has a backup tree and a Winter v1.1 tree.

Exact same-path Git blob comparison against the author's backup tree:
- GM1: 180 backup / 180 winter; 125 unchanged, 55 changed.
- TGX: 511 backup / 11 winter; 9 changed same-path and 2 additional winter TGX.
- Winter source payload: 67,116,279 bytes GM1 and 11,467,392 bytes TGX.

Changed GM1 names include `tile_buildings1/2`, castle, churches, cliffs, farmland, flat tiles, goods, land, rocks, sea, walls, workshops, trees/shrubs, body sprites for workers/animals/siege/combat units, and animation groups. This is a real gameplay-world winter art source, not just the previous preview-only GM1 catalog ZIP. It is a themed winter retexture, not proof of higher pixel resolution for every asset.

Added `tools/research/wintermod_gm1_probe.c` and `tools/research/wintermod_corpus_audit.py`, plus the `wintermod-hd-audit` Fast Track job. CI checks the upstream commit, MIT license/attribution, author backup deltas, GM1 structure and source SHA-256s, then runs the project's C GM1/TGX decoder over all 180 GM1 and 11 TGX files. It uploads only a metadata JSON report, never the proprietary/raw image payloads.

At journal time the audit workflow is queued/being re-triggered after correcting the source-root path and native tile-record counters; actual decode counts are not yet claimed. TYPE_MISC1 and any unsupported collection/TGX decode cases must remain explicitly listed as unresolved. No candidate asset is installed into the live game runtime by this audit.

Next: inspect the report per GM1 type and compare winter/base collection counts, parts, offsets, dimensions, RLE status and frame semantics. Only then select terrain/building/tree/unit resources for SHBE baking and full-scene renderer integration.
## 2026-12-05 — First full WinterMod native decode pass

Fast Track run [47415340410](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47415340410), WINTERMOD HD source audit: SUCCESS. Metadata-only JSON artifact ID 15885316272.

Verified from the pinned RazanCo v1.1 source tree:
- 180 GM1 files, 54,076 GM1 records, types 1:18 / 2:104 / 3:20 / 4:3 / 5:4 / 6:31.
- 20/20 TYPE_TILE files decoded; **5,665** multipart tile collections reconstructed; zero collection failures.
- 11/11 TGX files decoded; zero unsupported TGX in the C probe.
- The first probe skipped 697 TYPE_MISC1 records despite the decoder having an RGB555 path. Corrected probe now tests those records instead of skipping them.
- Removed a counter that added one extra decoded-entry count for each successful collection file; the next report will count source GM1 records only.

Still not accepted as runtime assets: MAP-to-GM1 semantics, exact original asset pairing, scene composition, sprite sorting and animation timing must be verified before installing any WinterMod resource into the game.