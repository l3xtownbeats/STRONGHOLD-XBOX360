# Stronghold HD → Xbox 360: reuse-first port policy

Updated: 2026-12-06

## Rule: reuse before rewrite

The source of truth is the existing Stronghold HD project and its exact original HD 1.11 data. Before implementing a subsystem, inspect the original executable, bundled modules, existing repository code and verified upstream implementations. If a component is portable and its semantics match HD 1.11, compile or reuse it directly. Keep only a thin Xenon/XDK adapter at the platform boundary. Do not create a second parser, text runtime, input router, simulation module or renderer for work already present and tested.

Every reused component must retain provenance (upstream URL/revision or source archive SHA-256), its existing tests, and a clear statement of whether it is compiled into the production `StrongholdHD.xex`.

## Already reused directly by the production XEX

The current `xbox360/CMakeLists.txt` already compiles these original-game data and text modules from `game/` without a second Xbox-specific implementation:

- `mlb_reader.c`, `tex_reader.c`, `tex_sections.h`
- `text_encoding.c`, `locale_runtime.c`
- `mission_text_runtime.c`, `campaign_text.c`
- `main_menu_text.c`, `dialog_text.c`

They are platform-neutral C data/runtime code. Keep them as the single canonical implementation. The XDK-specific filesystem layer supplies their input bytes; do not fork the parsers to call Xbox APIs.

The production target also compiles the existing bounded format/asset code: `map_decode.c`, `gm1_decode.c`, `tgx_decode.c`, `shbe_decode.c`, plus the MAP/GM1 scene, catalog, binding, projection and mesh modules. Continue extending these implementations rather than adding parallel decoders. Format compatibility and semantic validation remain required; portability alone does not prove that every game layer is understood.

## Reuse unchanged when verified

- Original HD data files: copy byte-for-byte; never transcode or regenerate game data unless a measured Xbox constraint requires a documented transformation.
- Portable C/C++ algorithms and data structures: retain source and behavior; replace only OS, threading, memory, I/O, timer, audio and graphics calls at explicit adapter boundaries.
- Existing host tests and independent reference tools: run them before and after platform integration. A host test is not a console acceptance test.
- Existing tested input core: reuse its state machine and tests, but apply the user's approved Xbox control mapping and bind real XAM/XDK polling callbacks.

## Must be adapted; do not copy the PC binary and call it a port

The exact Stronghold HD executable and bundled Bink/Miles/Windows DLLs are PE32/i386. Their machine code and Win32 ABI cannot execute natively on Xenon PowerPC. Reuse the original binary as the semantic reference and as input to the selected x86-32 PCRecomp pipeline; do not put those x86 PE files in the XEX load path as if they were Xenon modules.

Platform-specific implementations remain necessary for:
- Xenon/XDK entry, XAM controller polling, Xenos GPU presentation and texture upload, console filesystem paths, save devices, audio output and timing.
- Win32 API calls: use a verified HLE implementation or a narrow native shim that preserves observed behavior.
- Bink/Miles: use a real Xenon-compatible library only when its ABI, license, dependencies and runtime behavior are verified; otherwise implement the exact imported API surface over XDK audio/video. Matching export names in an x86 DLL is not proof of executable compatibility.
- PE32 loading, guest memory, x86 calling conventions, x87, SEH, relocations, imports and PCRecomp output: these are guest-compatibility responsibilities, not portable gameplay code.

## Required integration discipline

1. Search the repository and the pinned upstream/source archive before adding a new module. Extend the canonical implementation if the behavior belongs there.
2. Keep platform-neutral logic free of XDK headers and syscalls. Put hardware calls behind small interfaces/adapters.
3. Do not copy a second version of a parser or gameplay algorithm into `xbox360/` when `game/` or an existing tested module already provides it.
4. Add the original module's tests to Fast Track. A module is not "integrated" merely because its source file exists.
5. Link reused code into the one production target, `StrongholdHD.xex`; do not create a second release executable or change the approved filename.
6. Mark a component as reused only after compile/link and tests pass. Mark it as runtime-verified only after it is exercised through the real game path.
7. Preserve the original game's rules and callbacks. Do not substitute independently invented economy, placement, pathfinding or order behavior.

## Immediate implementation action

The Fast Track workflow now compiles every `game/*.c` source together with each existing `game/tests/test_*.c` test as a regression suite. This protects the directly reused original-game text/data runtime from accidental divergence.
