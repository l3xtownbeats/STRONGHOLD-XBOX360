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
