# Stronghold — Xbox 360 FREEBOOT port audit

Audit date: 2026-12-03  
Target: Xbox 360 RGH/JTAG / FREEBOOT, launchable from Aurora

## Verified input archive

The repository contains 30 RAR5 volumes:

- Total compressed size: **704,588,614 bytes**
- All 30 volumes present with expected sizes and the RAR5 signature `52 61 72 21 1A 07 01 00`
- 7-Zip test: **Everything is Ok**
- Outer archive extraction: 22 files, 701,184,997 bytes

The original InstallShield 6 payload was read with `unshield`. Extraction completed successfully:

- **2,854 files** extracted from the installer CAB.
- **817,454,021 bytes** of extracted files.
- The game payload is under `App_Executables/`.
- Important content is present: `stronghold.mlb`, `sh.tex`, `gm/`, `gfx/`, `gfx8/`, `fx/`, `binks/`, and `Maps/`.
- The extracted manifest includes 1,933 WAV files, 503 TGX files, 180 GM1 files, 95 BIK videos and 63 MAP files.

The extracted game data matches the directory layout documented by the Sourcehold reimplementation, subject to normalizing directory case where needed (the installer uses `Maps/`, while Sourcehold's README names `maps/`).

## Original executable: confirmed not an Xbox binary

Main installer executable:

- File: `Stronghold/Disk1/Stronghold.exe`
- Size: **2,232,320 bytes**
- SHA-256: `28e538e3d0a116ac3637d1bb20abbc80d4577a66f7ce6812e4408c9dd5718459`
- Format: **PE32, Intel i386, Windows GUI**
- Imported libraries: `KERNEL32.dll`, `USER32.dll`, `GDI32.dll`, `comdlg32.dll`, `ADVAPI32.dll`, `ole32.dll`, `WSOCK32.dll`, `WINMM.dll`, `binkw32.dll`, `mss32.dll`, `DPLAYX.dll`, `DDRAW.dll`.

This is a Windows x86 game executable, not an XEX and not PowerPC code. Renaming it, wrapping it in an XBLA/STFS container, or changing the extension cannot make it launch on Xbox 360. DirectDraw/DirectPlay/Miles/Bink dependencies also need replacements or compatibility implementations.

## Candidate engine route

The public [Sourcehold](https://github.com/sourcehold/Sourcehold) project is an MIT-licensed reimplementation of Stronghold 1. Its parser code understands original assets, which makes it a useful code and format reference. However, the upstream README marks it frozen and early-stage; the current source is **not a complete playable replacement**:

- Its main loop routes only the menu and exit states.
- `World::Play()` is a development scene that places test entities (deer, lord and tree variants), not the original campaign simulation.
- It currently depends on SDL2, OpenAL and FFmpeg and has no Xbox 360 target.

Therefore, merely compiling Sourcehold into an XEX would not deliver the full Stronghold game.

## Xbox 360 toolchain route

The strongest current native route is [xenosworks/xsdk](https://github.com/xenosworks/xsdk):

- GCC 15.3 toolchain targeting `powerpc-xsdk-elf`.
- Its `elf2xex.py` converts a linked ELF into XEX2 for the retail kernel on RGH/JTAG.
- The repository documents on-console validation of the SDK and includes SDL3/gamepad/audio samples.
- Related ports include SDL3 for Xenon and FAudio for Xenon.

This provides a credible XEX build system. It does **not** make the original Windows executable compatible by itself.

## Engineering sequence for the actual port

1. Use the extracted `App_Executables/` directory as the original data source; retain an inventory and hashes.
2. Start from Sourcehold's asset parsers and scene/rendering code, but treat the gameplay implementation as incomplete.
3. Add an Xbox 360 target using xsdk and generate a real XEX2 title.
4. Replace/adapt SDL2 input and display handling for SDL3/xsdk; map the Xbox controller to mouse-like menu interaction and camera movement.
5. Replace OpenAL with FAudio/xsdk audio; initially skip Bink cutscenes, then add a decoder path if practical.
6. Implement a Xenos renderer and fix all PC little-endian assumptions for the console's big-endian PowerPC CPU.
7. Implement the missing Stronghold simulation/campaign systems and test on the actual RGH console.

## Current status (do not misread)

- Archive integrity: **PASS**
- InstallShield extraction: **PASS**
- Game assets identified: **PASS**
- Original EXE identified as Windows x86: **PASS**
- Native Xbox 360 build system selected: **xsdk**
- Stronghold source/gameplay port: **NOT YET BUILT**
- `default.xex` for Stronghold: **NOT YET PRODUCED**
- Aurora/hardware test: **NOT YET PERFORMED**

A bootable XEX, when produced, will still require a console test; CI or a host-side build alone cannot certify that it runs correctly on the user's particular RGH/JTAG hardware.


## Follow-up source audit and CI bring-up — 2026-12-03

### Sourcehold code audit (upstream snapshot 779cc325103148eb85f1ae16790c196d50d5059e)

The upstream Sourcehold code has been inspected beyond its README:

- `src/Game.cpp`: `MainLoop()` currently routes `MAIN_MENU` and `EXIT_GAME`; there is no completed campaign state machine there.
- `src/World.cpp`: `World::Play()` creates a debug layout of deer, a lord and tree variants. It is not the original Stronghold campaign simulation.
- `src/GameManager.cpp`: initialization calls SDL display/renderer setup and OpenAL directly; the asset manager loads MLB/TEX and TGX/GM1/ANI/BIK assets.
- `src/Rendering/Renderer.cpp` and `src/Rendering/Texture.cpp`: the renderer relies on SDL2's accelerated renderer and render-target textures. A platform port needs a compatible SDL renderer backend or a replacement renderer; changing only the window/input layer is insufficient.
- OpenAL calls are used directly by the audio classes. BIK playback is tied to a separate video path.

Result: Sourcehold remains useful for original asset parsers, menu/UI structure and gameplay-system references, but it is not a finished game engine that can simply be linked into an XEX. The console port still needs the renderer, input, audio and video adaptation, plus the missing campaign/gameplay implementation.

### First CI XEX build attempt

Workflow run `47036228094` reached the cross-toolchain build step, then failed before compiling the Stronghold probe. The exact error was:

```
tools/toolchain/build.sh: Permission denied
exit code 126
```

The upstream xsdk script is present but not executable in the checkout. The project workflow was corrected to invoke it explicitly through Bash:

```sh
PREFIX="$HOME/xsdk-gcc" WORK="$HOME/xsdk-gcc-work" JOBS="$(nproc)" bash tools/toolchain/build.sh
```

The fix is committed on `main` as `416530066d725cc08768cc0ab1a028c675ea5470`. A second Actions run (`47036575111`) was observed in progress after the fix. At that observation point no XEX artifact had been produced yet.

### Current milestone boundary

- Native XEX build pipeline: configured; first failure isolated to script permissions; retry launched.
- Stronghold renderer/game integration: not started.
- Playable campaign: not implemented by Sourcehold upstream and not yet ported.
- Physical RGH/JTAG test: not performed.


### SDL-xenon compatibility audit — 2026-12-03

Checked the actual `xenosworks/SDL-xenon` branch `xenon` (SDL 3.4.10), rather than assuming it provides an Xbox video backend. Its `docs/README-xsdk.md` states:

- SDL audio is adapted to xsdk's `xsdk_audio_*` output.
- Up to four Xbox controllers are exposed through `XamInputGetState` / `XamInputSetState`.
- Threads, timers and filesystem paths are backed by xsdk.
- **There is no Xbox video, renderer or GPU driver** in this SDL port; only dummy/offscreen video drivers are available. Titles must draw through xsdk's GPU layer or vulkan4xenon.

This changes the integration decision: SDL-xenon can be considered for input/audio/thread portability, but it does not solve Sourcehold's existing SDL_Renderer dependency. A dedicated renderer adapter on top of xsdk/Xenos (or a deliberate Vulkan/vulkan4xenon route) remains mandatory.

### Asset parser dependency audit (Sourcehold snapshot 779cc325103148eb85f1ae16790c196d50d5059e)

The parser classes are not equally portable:

- `MlbFile` and `TexFile` use the common stream-based `Parser` and can be isolated for a first native data-validation test.
- `TgxFile` and `Gm1File` allocate and populate Sourcehold `Surface` / `Texture` objects and use SDL surface locking. Their binary decoding routines can be retained, but surface output must be replaced with Xenos texture upload or a neutral CPU bitmap buffer.
- `MapFile` uses zlib's PKWARE `blast` decompressor, a Sourcehold `Surface`, and preview-texture allocation. Decompression can be separated; preview upload requires the new renderer.
- `AniFile` currently recognizes RIFF chunks but leaves the `anih`, `rate`, `seq ` and `LIST` chunk contents as TODO. It is not a finished animation implementation.
- `BinkVideo` is coupled to FFmpeg and OpenAL in the existing PC code; a first game boot should be designed to skip FMVs until video decode/audio playback are ported.

**Recommended sequence from this audit:** first prove XEX + Xenos display + controller + filesystem; then validate `stronghold.mlb`/`sh.tex` with a lightweight parser; then upload/render a single TGX image; then implement GM1 atlas/tile rendering and MAP decompression; then wire menus and campaign flow. FMVs remain optional until later.


## Native XEX speed and asset-renderer milestone — 2026-12-03

### Build pipeline optimization

The Xbox build workflow is now pinned to xsdk commit `7ae10f3d8425e2d5088ecf0523ffcb49f3ec565c` and uses a GitHub Actions cache for the compiled Xenon GCC/binutils/newlib toolchain.

Build-time reductions implemented:

- On a cache hit, the multi-stage Xenon compiler build is skipped entirely.
- The SDK build requests only `build/libxsdk.a` and `build/host/libxsc.so`; it does not build the SDK's full sample/probe suite.
- `JOBS=$(nproc)` and Ninja parallel builds use all runner CPUs.
- The title uses Release mode.
- The shader build uses the runner's GLSL compiler, with the xost host compiler built as an explicit SDK target.
- GitHub Actions cancels superseded builds on a branch.
- CI publishes a named XEX2 and an Aurora-friendly `default.xex`.

The first uncached build still has to build the cross-toolchain. Subsequent builds on that branch restore it from cache.

### Native Xenos rendering progress

The XEX now has a minimal native textured-quad renderer:

- XSDK Xenos GPU + 720p present loop.
- GLSL vertex/pixel shaders compiled by `xsdk_add_shaders`.
- Xenos tiled `R8G8B8A8` texture upload and GPU cache invalidation.
- Aspect-preserving textured quad, with transparent pixels composited over the dark background.
- White diagnostic overlay through XSDK's text renderer; the overlay includes a Cyrillic sample.
- Controller polling via XAM and Back-to-dashboard exit.

The renderer tries the original Stronghold TGX startup resources in this order: `gfx/logo1.tgx`, `gfx/startup screen.tgx`, `gfx/frontend_main.tgx`. When none can be decoded, it falls back to a GM1 sprite candidate: `gm/icons_front_end.gm1`, `gm/interface_buttons.gm1`, or `gm/icons_front_end_combat.gm1`.

### Asset decoder coverage

- MLB text parser: little-endian records and UTF-16LE-to-UTF-8 preview.
- TEX string parser: offset-table validation and UTF-16LE strings.
- TGX decoder: little-endian dimensions, literal/repeat/transparent RLE and palette-bank mode.
- GM1 decoder: entry offsets/sizes, 16-byte image headers, TGX-backed interface/font/constant-size entries, palette animation entries, and uncompressed RGB555 images.
- GM1 type 3 tile collections are deliberately rejected by the first-entry decoder; they require grouped collection/atlas metadata and are a separate next-stage implementation.

Host fixture tests exercise the parsers, RLE/palette cases, malformed bounds, GM1 animation palette selection and RGB555 conversion. The native XEX build for this expanded target is being validated by GitHub Actions; a physical console test has not yet been performed.

### Format choice

For this unsigned Freeboot/RGH/JTAG development build, the preferred deployment is a normal title folder containing `default.xex` and a sibling `data/` directory. GOD is not appropriate for this intermediate homebrew build and does not improve launch/debug iteration. A container format can be reconsidered only after the full game port is stable.


## MAP preview decoder — 2026-12-03

Added a first-stage MAP preview reader on branch `xbox360/map-decoder`:

- validates the little-endian MAP magic and first section header;
- bounds compressed input to the original Sourcehold 32 KiB section limit and uncompressed preview data to 8 MiB;
- vendors Mark Adler's PKWARE DCL `blast` decoder from zlib contrib/blast, retaining its original license and copyright notice;
- feeds the decoder from a bounded memory callback and rejects incomplete or over-capacity output;
- checks the decompressed byte count and reports IEEE CRC32 status without rejecting a CRC mismatch, matching Sourcehold's warning-only behavior;
- reconstructs the first section's 256-colour RGB555 palette and square indexed preview into RGBA8;
- tries the first decodable `.map` in `data/maps` only after TGX and GM1 startup candidates fail, then displays that preview on Xenos.

Host fixtures include a generated uncoded-literal PKWARE stream, palette expansion, CRC verification/mismatch reporting, bad magic and compressed-length rejection. Full MAP terrain, height, object, resource and campaign sections are still not parsed; this is a preview-only milestone.


## GM1 isometric terrain tiles — 2026-12-03

Added a CPU-side decoder for the 30×16 packed land diamonds in GM1 TYPE_TILE resources. It uses the original 16-row diamond mask, explicitly decodes RGB555 as little-endian for Xenon PowerPC, validates every 512-byte tile payload and rejects bad offsets/truncated entries.

The native diagnostic title now builds an optional, deterministic 40×40 isometric field from `data/gm/tile_land8.gm1`, uploads it as an Xenos texture, and provides a controller toggle (Y) between the startup asset and the terrain demo. The host fixture validates the diamond mask, RGB555 output, empty transparent corners and malformed bounds. Building/decoration TGX overlays, map tile selection from the actual MAP terrain data, scrolling camera and campaign simulation remain incomplete.


The terrain demo canvas has been extended to 2560×1024. Its textured quad now uses a vertex-shader UV rectangle so the 1280×720 viewport can pan across the enlarged isometric field without rewriting GPU vertex memory each frame. Left stick pans; RT doubles movement speed. The shader receives the crop rectangle as one vertex push-constant vector. This keeps camera motion GPU-side and avoids a per-frame CPU rebuild/upload of the map image.


The X button now switches independently to the first decodable map preview while Y switches to the GM1 terrain demo. The startup TGX/GM1 artwork remains the default whenever it is available. This makes the compressed MAP preview test accessible even when normal startup artwork exists.


## Aurora deployment packaging — 2026-12-03

The native build workflow now assembles a deployable XEX-folder ZIP after a successful link:
- `Stronghold360_Aurora/default.xex` for Aurora title discovery;
- `Stronghold360_Aurora/StrongholdXbox360.xex` for the named build;
- Russian installation instructions for HDD1:\\Games;
- a `data/` placeholder with the expected original Stronghold asset layout;
- `SHA256SUMS.txt` for the two XEX files and package ZIP.

The package does not contain proprietary Stronghold resources. It is an installable development shell for the current renderer/asset diagnostic milestone, not a complete playable campaign.


## Xbox 360 gamepad control pass — 2026-12-03

Committed controller improvements in `xbox360/main.c`:

- Replaced the raw left-stick threshold/divide mapping with an axial 7,849-unit dead zone and a 35% linear / 65% cubic response curve.
- Added analog LT precision and RT fast-pan modifiers; pressure continuously adjusts the pan rate rather than switching abruptly on any trigger contact.
- Added sub-pixel camera-motion accumulation to avoid low-deflection movement being lost to integer rounding.
- Added edge-triggered A recenter and B startup-art return actions; Y terrain and X MAP preview remain edge-triggered toggles.
- Removed the controller-driven background colour diagnostic so stick movement no longer flashes/tints the rendered view.

Current bindings are documented in `xbox360/README.md`. This is the input layer for the renderer/asset test milestone; it does not claim that full RTS selection, cursor, building, or combat controls are implemented. CI and physical-console validation are still required.

- D-pad: digital camera nudges; diagonal presses are normalized so diagonal travel is not faster than cardinal travel.
- Camera bounds are clamped to zero when the source image is smaller than the display, avoiding negative camera coordinates.


## MAP container reverse-engineering pass — 2026-12-03

Added `MAP_FORMAT_XBOX360.md` (commit `ce806bcc9bec1173c5034abd936816c9234a62a0`) with a source-backed breakdown of the original MAP container:

- Preview block and PKWARE DCL decompression are already implemented in `map_decode.c`.
- The custom description and 100/150-slot section directory follow the preview; the current Xbox decoder deliberately stops before them.
- Documented known gameplay sections, including terrain data (1002), building/non-buildable terrain data (1003), height/stairs (1005), movement flags (1006), and texture variation (1008).
- Recorded the 80,400-value serialized tile-grid layout and the need to validate Stronghold 1 section sizes/order against the actual bundled maps before rendering.

This is format research/documentation only. It does not yet load real campaign terrain, buildings, units, or scenario state. The next implementation step is a bounded directory/section reader with synthetic host fixtures, followed by validation against actual Stronghold 1 maps.



## MAP container and section extraction — 2026-12-03

Implemented in `xbox360/map_directory.c/.h` and wired into the native title:

- `stronghold_map_container_parse()` walks the MAP magic, preview block, compressed description, length-prefixed U1–U4 blocks, reserved DWORD, and section directory.
- The parser accepts the documented 100- and 150-slot directory sizes and bounds-checks the directory and section-data region.
- Directory entries are checked for valid IDs, nonzero lengths, supported compression flags, valid raw sizes, duplicate IDs, out-of-range data and overlapping stored ranges.
- `stronghold_map_directory_get_section()` returns a checked view of stored bytes.
- `stronghold_map_directory_decode_section()` copies raw sections or inflates PKWARE-DCL sections, checks the inner size fields and rejects CRC mismatches.
- The XEX MAP-preview path now attempts full container validation and bounded extraction of section 1005 (height/stairs candidate) before displaying the existing preview. The extraction is diagnostic only; the bytes are not yet mapped to world coordinates or drawn as terrain.
- Section output is capped at 8 MiB in the XEX path.

Added `xbox360/tests/test_map_directory.c` and extended the host-test workflow. The tests cover both directory slot variants, raw section access/extraction, truncation, duplicate IDs, full container walking and declared-data bounds. CI reported PASS for these synthetic fixtures on commit `b844d3000a71e43c6d93548d2cb84df25cc4ca7a`.

**Important limitation:** these fixtures prove parser behavior against constructed valid/invalid structures; they do not prove compatibility with every original Stronghold 1 map. Real bundled MAP files must still be exercised on host and console before the tile-section interpretation is treated as confirmed. No real terrain rendering, object placement, units, economy or campaign gameplay has been added by this milestone.


## MAP tile-layer indexing milestone — 2026-12-03

Added `xbox360/map_tiles.c/.h`:

- bounded layer views for exactly 80,400 serialized tile entries at 1-, 2- or 4-byte little-endian widths;
- checked value reads with no host-endian assumptions;
- integer-only serialized-index to row/column/screen-tile conversion;
- mirrored row lengths from 2 through 400 and back to 2;
- binary-search row lookup and screen coordinates in the 0–400 lattice.

The XEX MAP diagnostic now probes typed layers 1002, 1003, 1005 and 1008 after container validation, decodes them within the 8 MiB section cap, and verifies the 80,400-entry layout before accepting a layer view. It logs a center sample and its translated screen-tile position. This is data validation, not terrain rendering.

Host tests cover typed little-endian reads, invalid widths/sizes, key row boundaries and uniqueness of all 80,400 screen-tile coordinates. The complete strict host-test workflow passed on commit `d6dc0a05efc777fbcb2020036ef8f0cff1b415f6`. The subsequent XEX integration commit is `8ff6f80d70abff87456b60638034b789e518e942`. Its host-test run `47063646472` passed all parser and tile-grid stages. Native XEX build run `47063646592` completed successfully: XEX size 503,808 bytes, SHA-256 `30e5596cce3386567e8f83b14d5c05e53e8037163ce211f1b487490cea162b03`; Aurora ZIP SHA-256 `09b0fd09cd0bfa627a7805974d99623e655471bf5d2817357f00559e57c4e787`. Artifact ID `15699260702` (expires 2026-12-17). This is still the diagnostic/asset-validation XEX, not a playable campaign build.

The tile-grid interpretation is still based on reverse-engineered Sourcehold structures and needs validation against original Stronghold 1 map files. Real MAP tile IDs have not yet been mapped to GM1 atlas entries, and the renderer still shows the preview/diagnostic terrain rather than a real campaign map.


## Additional MAP section coverage — 2026-12-03

Extended the XEX diagnostics to validate typed 80,400-entry streams for sections 1004 (tree/rock identifiers, 16-bit) and 1006 (movement-direction flags, 8-bit), alongside sections 1002, 1003, 1005 and 1008. Section 1001 is now reported with stored/unpacked lengths and compression flag only; its element width is intentionally not guessed. This adds data-layer coverage, not rendering or game logic. The interpretations are based on Sourcehold reverse engineering and still require validation against original Stronghold 1 maps.

Code commits: `d5aa9a7096e1b9290935411dbaf7f203f0a8ee71` and follow-up correction `58d458bbedc9760d21456b8e794712d5c01f2245`. CI was triggered for the first integration commit; the corrected latest commit's run status is being checked separately.


Follow-up: section 1001 is now also decoded as a 16-bit tile stream. This width comes from Sourcehold's explicit `Section1001._TYPE_ = "H"` declaration; it is no longer treated as an unknown-width section. The current XEX layer list is 1001/1002/1003/1004/1005/1006/1008. Latest code commit: `07f05419ff431534fa251857d129d9d496d1fe4f`. Host-test run `47064325367` and XEX build run `47064325423` were queued/in progress at this status update.


## Original MAP-file audit harness — 2026-12-03

Added `xbox360/tools/inspect_stronghold_maps.c`, a host utility that opens extracted original `.map` files, validates the complete container/directory, decompresses typed layers 1001/1002/1003/1004/1005/1006/1008 within an 8 MiB cap, and checks their 80,400-entry element widths. It reports absent sections separately from decode failures and size mismatches.

Extended `.github/workflows/inspect-cab.yml` so the existing InstallShield extraction job runs this utility over MAP files found in the extracted original game payload. The workflow uploads a text-only `map-validation.txt` report and does not redistribute the game's proprietary assets.

The strict synthetic host-test workflow passed on code commit `07f05419ff431534fa251857d129d9d496d1fe4f` (run `47064325367`). The host-test run for the added audit utility is `47064418887`; the XEX build is `47064418860`; the extracted-original-MAP audit is `47064443593`. These three runs were still in progress at the time of this update. No compatibility claim against original MAP files is made until the audit report is reviewed.

## Video mode roadmap — 1080p gate G5b (2026-12-03)

**G5b is strictly downstream of the first successful real-terrain G5 result at 720p.**
The existing 720p presentation path is the compatibility baseline and must not be
modified or destabilized to implement 1080p before G5 passes. Until then, 720p
remains the default output mode.

### Fixed framebuffer and EDRAM constraints

- 720p RGBA8 framebuffer: 3,686,400 bytes.
- 1080p RGBA8 framebuffer: 8,294,400 bytes.
- 10 MiB EDRAM: 10,485,760 bytes.
- A full 1080p RGBA8 color target plus a 1080p depth target does not fit.
  **1080p terrain rendering must not allocate or depend on a depth buffer.**
- The terrain renderer uses painter's ordering; depth testing is not a requirement
  for the terrain pass. This does not imply that later object/effects passes can
  never require depth.

### Two selectable presentation paths

1. **720p render + 1080p output upscale (default until G5b passes).**
   Render using the existing 1280x720 presentation path and upscale at output.
   The implementation and quality must be measured on Xenon; the phrase
   "zero cost" is not assumed until profiling confirms it.
2. **Native 1080p slab rendering (G5b).**
   Render horizontally in two 540-row slabs:
   - one slab: 1920 x 540 x 4 = 4,147,200 bytes;
   - two slabs cover the 1920 x 1080 frame;
   - resolve/copy each slab with explicit source/destination bounds;
   - validate the shared boundary for seams, missing rows, duplicated rows,
     filtering discontinuities and stale pixels.
   A single 960-row slab (7,372,800 bytes) is an alternative only if measured
   EDRAM headroom and resolve behavior justify it. It is not the initial design.

### CPU and frame-budget policy

- Build static terrain geometry once when loading a map and reuse it across frames.
- Avoid per-tile texture/material changes; preserve material batching.
- Track CPU time by frame stage: map visibility, terrain command generation,
  painter ordering, draw submission, resolve/upscale and presentation.
- Target terrain-only 1080p at 60 FPS; 30 FPS is the minimum G5b acceptance floor.
- Full-game target is selected only after G6/G7 profiling: 1080p/30 or 720p/60.
- Report terrain-only and full-game FPS separately. Do not extrapolate one from
  the other.

### G5b acceptance checklist

G5b can be marked PASS only with console evidence:
- native 1080p path completes without GPU timeout;
- two 540-row slabs produce a complete frame without a visible seam;
- no missing/duplicated rows, stale slab contents or resolve artifacts;
- painter ordering remains correct;
- terrain-only frame rate is at least 30 FPS (60 FPS target);
- upscale path 720p -> 1080p is selectable and visually checked;
- menu mode switching does not corrupt the 720p fallback;
- UART timing/frame metrics and console screenshots are attached to the run.

### Sequencing and release status

1. Close G2/G3 and build a reproducible MAP-to-GM1 mapping (G4).
2. Render actual Stronghold 1 terrain at 720p and obtain the first console
   screenshot (G5).
3. Only after G5 passes, implement the 1080p output path, slab rendering and
   seam tests (G5b).
4. Profile G6/G7 before selecting the full-game resolution/FPS target.

1080p/G5b is an optional post-G5 milestone and is **not a requirement for G10**.
A fully accepted 720p release remains possible if all G10 criteria pass.
Current status: 720p presentation code exists but has no confirmed console
runtime result; G5 is not yet passed. Native 1080p/G5b is not implemented.


## External reference audit (2026-12-03)

See [EXTERNAL_REFERENCE_AUDIT.md](EXTERNAL_REFERENCE_AUDIT.md) for source findings, exact upstream file locations and license/provenance checks.

Key result: the MIT Gm1KonverterCrossPlatform decoder describes TYPE_TILE as a 512-byte 30x16 RGB555 diamond followed by an optional RLE overlay. Its `TileObjectCodec.DrawImageOnTop` starts parsing at byte 512 and handles literal, transparent, repeated-pixel and newline tokens. Therefore the observed bytes after 512 are consistent with an overlay stream, not a standalone TGX file or fixed 448-byte padding. The local decoder currently exports the diamond only; overlay composition remains open pending differential pixel tests.

Sourcehold MAP documentation independently labels 1036 as terrain roughness/patch data (exact terrain meaning unresolved) and 1037 as earth/sand/grass texture data in SHC. The reference explicitly warns that most semantics reflect Crusader and may differ in Stronghold 1. This is supporting evidence, not a final semantic verdict for the Stronghold 1 corpus. M3 and per-bit meanings remain unconfirmed.

License gate: Sourcehold MIT; sourcehold-maps GPL-3.0; OpenSHC GPL-3.0; Gm1KonverterCrossPlatform MIT. No third-party code or game assets were imported.

The same external audit also reconciles the diagonal-neighbor count: `map_tiles.c` defines a diamond lattice with 200 rows ascending 2..400 and 200 descending 400..2. The exact T7/T4 offsets `(x+1,y+1)` and `(x+1,y-1)` each produce 80,000 valid pairs, 160,000 combined per map. The rectangular-grid pair formula was the wrong model for this lattice.
