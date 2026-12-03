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
