# Sourcehold upstream assessment — Stronghold HD Xbox 360 port

Audit date: 2026-12-08  
Upstream: https://github.com/sourcehold/Sourcehold  
Audited master: 779cc325103148eb85f1ae16790c196d50d5059e (2024-07-08)  
GitHub-reported license: MIT. Static review only; no code copied.

## Decision

Sourcehold is a useful independent reference for Stronghold asset formats and UI resource usage, **not a ready-made engine or Xbox 360 port**. Keep our xSDK + direct Xenos + hybrid PE32 static-recompilation architecture. Do not wholesale import Sourcehold or add SDL2/OpenAL/FFmpeg/EnTT to the production XEX.

The upstream README describes an early-stage reimplementation, explicitly not intended to be 100% accurate, and says development is frozen pending the Stronghold Definitive Edition.

## Repository/build profile

- Recursive tree: 218 tracked files; main implementation is C++ under src/.
- Dependencies documented upstream: SDL2, OpenAL, FFmpeg (avcodec/avutil/avformat/swscale), zlib PKWARE blast, EnTT, ghc filesystem and cxxopts (three submodules).
- CMake host build; CI matrix macOS, Ubuntu, Windows. No Xenon/XDK/xSDK/XEX target or Xbox validation found.
- No releases listed on repository page at audit time.

## Valuable implementation references

| Source | Observed behavior | Relevance |
|---|---|---|
| src/Parsers/TgxFile.cpp | TGX token/RLE decoder: literal, repeated, transparent runs, line breaks; 16-bit pixel conversion. | Independent reference for deterministic pixel-hash parity tests. |
| src/Parsers/Gm1File.cpp | Parses GM1 directory and seven data types; creates atlases and extracts 30×16 tile diamonds; palette-based animation frames. | Compare entry metadata, collection boundaries, palette selection and tile composition. |
| src/Parsers/MapFile.cpp | PKWARE/implode decompression via blast; extracts palette-indexed preview. | Preview-section and compressed-stream reference only. |
| src/Parsers/MlbFile.cpp | Reads string records and UTF-16-like text. | Initial structural reference; exact length/encoding needs validation. |
| src/Parsers/AniFile.cpp | RIFF/ACON recognition and chunk walking. | Container reference only; recognized chunks are skipped/TODO. |
| src/Rendering/BinkVideo.cpp | FFmpeg-based Bink decode. | Behavioral reference only; do not assume FFmpeg is viable on Xenon. |

GUI sources provide concrete menu atlas indices, resource paths and mission-1 narrative asset references. Useful for comparing our resource manifest and Russian localization coverage.

## Critical incompleteness — not a playable engine

- MapFile::LoadFromDisk parses the preview and returns; it does not reconstruct full terrain, objects or mission state.
- MapFile::ComputeCRC32 returns zero.
- GameMap::LoadFromDisk allocates 160×160 cells and fills them with random tile indices after calling the preview parser; actual mission terrain is not loaded.
- World::Play spawns a debug scene (lord, deer and tree variants) and runs a basic render/update loop.
- Building::Preview, Building::Render, CoordToGlobalIndex and CoordToLocalIndex are stubs.
- ECS::Manager.cpp is effectively empty; current ECS is basic Position/EntityType/Animation data and sprite rendering, not Stronghold simulation.
- ANI chunk parsing skips contents; campaign/menu paths and GUI interactions contain TODOs or commented-out sections.
- Parser::GetData issues stream.read but returns true without checking the actual byte count; several parsers also rely on unchecked lengths/offsets and typed pointer reads. Treat code as research, not production-safe parser code.

## Xbox 360 portability

| Subsystem | Decision | Reason |
|---|---|---|
| TGX/GM1/MLB/map-preview algorithms | Study and selectively port | CPU-side formats are portable in principle; add bounded readers, explicit little-endian reads, overflow checks and fixture parity. |
| SDL2 renderer/Surface/Texture | Do not port wholesale | Conflicts with direct Xenos renderer and adds dependencies. |
| OpenAL | Do not port | Use native Xbox audio architecture. |
| FFmpeg Bink | Do not port wholesale | Dependency/runtime/memory cost; separate Bink support gate. |
| EnTT | Reference only | Additional dependency; current ECS is not a completed simulation. |
| GUI/menu logic | Reference selectively | Useful resource indices and screen flow, but coupled to SDL desktop input/rendering. |
| World/building logic | Not a source of completed game logic | Current world is debug-only and building methods are stubs. |

## Recommended follow-up

1. Preserve current target architecture and dependency set.
2. Build a parser comparison harness against locked Stronghold HD assets, starting with TGX and gm/tile_land8.gm1; compare decoded dimensions, atlas entries, tile collections and pixel hashes.
3. Harden our parsers with bounded reads, overflow checks and malformed/truncated fixtures. Sourcehold is an independent reference, not the oracle.
4. Reverse-engineer the full MAP mission format separately; Sourcehold does not solve it. Keep original PE32 evidence authoritative for gameplay behavior.
5. Use GUI asset references to expand the resource manifest and Russian UI checks while retaining native controller navigation.
6. If any algorithm is adopted, record source file/function, MIT notice, local modifications and tests; verify exact LICENSE and third-party licenses before copying.

## Evidence boundary

Static source review of upstream README, recursive tree and listed files; no upstream build/runtime test. This research closes no Xbox project gate and does not establish Xenia, physical-console or gameplay acceptance.

### Files reviewed

README.md, CMakeLists.txt, .github/workflows/sourcehold.yml; src/Parsers/{Parser,MapFile,Gm1File,TgxFile,MlbFile,AniFile}.cpp; src/{GameManager,Game,World,GameMap,Building}.cpp; src/ECS/{ECS,Manager}.cpp and ECS/System/RenderSystem.cpp; src/Rendering/{Renderer,Texture,Tileset,BinkVideo}.cpp; src/Audio/{Audio,Song}.cpp; src/Events/{EventHandler,Keyboard,Mouse}.cpp; src/GUI/{MainMenu,Ingame,NarrScreen}.cpp; src/Startup.cpp.
