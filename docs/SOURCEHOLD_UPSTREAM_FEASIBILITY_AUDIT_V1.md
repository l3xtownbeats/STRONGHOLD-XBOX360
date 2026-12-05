# Sourcehold Upstream Feasibility Audit V1

Audit date: 2026-12-05  
Upstream: `sourcehold/Sourcehold`  
Audited upstream ref: `779cc325103148eb85f1ae16790c196d50d5059e`  
Upstream license: MIT (`LICENSE`, blob `68eef706ef1cb8dc9afee56a2b4caa691d57401c`)  
Target repository: `l3xtownbeats/STRONGHOLD-XBOX360`  
Scope: public upstream source/CMake inspection only. No proprietary game archives or assets were extracted or copied.

## Executive result

A significant legal upstream candidate exists: **Sourcehold is an MIT-licensed, open-source re-implementation of Stronghold 1**. It is not the original Firefly source code and explicitly does not promise 100% original-game accuracy. Its README says development is frozen pending the Stronghold Definitive Edition situation and describes the engine as early-stage.

This changes the source-intake position: there is a reusable public C++ engine/research codebase, so the project is not limited to writing every subsystem from scratch. However, the audited revision is **not a playable game implementation ready to compile for Xenon**. Several key gameplay classes are stubs or debug scaffolding. Treat Sourcehold as a source of parser, asset, UI, and research components—not as a completed Stronghold simulation or an original-source port.

## Provenance and license

- Repository: https://github.com/sourcehold/Sourcehold
- Exact audited commit: `779cc325103148eb85f1ae16790c196d50d5059e`
- `LICENSE` declares MIT, copyright 2019 Julian Offenhäuser.
- Upstream README identifies it as an open-source engine re-implementation, not a 100%-accurate source port.
- The upstream project depends on SDL2, OpenAL, FFmpeg (avcodec/avutil/avformat/swscale), zlib blast, and the EnTT, gulrak/filesystem, and cxxopts submodules.
- No upstream source files were copied into this repository in this audit. Before any code import, preserve the MIT notice and separately audit every submodule/dependency license and version.

## Direct source evidence

The following findings are from the audited upstream commit, not assumptions based on repository descriptions.

| Area | Evidence | Finding |
|---|---|---|
| Build composition | `CMakeLists.txt`, `src/CMakeLists.txt` | C++ application split across System, Common, SDL, FFMPEG, Audio, Events, ECS, GUI, Rendering and Parsers libraries. |
| Building | `src/Building.cpp` | `Preview()` and `Render()` are empty; `CoordToGlobalIndex()` and `CoordToLocalIndex()` return 0; `PlaceAt()` only stores coordinates and marks the object placed. No authoritative placement validation, footprint, cost, construction or entity lifecycle is implemented here. |
| Map loading | `src/GameMap.cpp` | `LoadFromDisk()` loads a MAP parser and GM1 tileset, then fills the displayed tile vector with random tile indices. This is a visual/debug map, not gameplay terrain reconstruction. |
| MAP parser | `src/Parsers/MapFile.cpp` | Validates the MAP magic, reads the unknown header word, then calls `ParsePreview()`. This path does not establish a complete authoritative gameplay-map decoder. |
| World loop | `src/World.cpp` | `World::Play()` spawns a hard-coded showcase of deer, lord and tree entity types, then runs the render/ECS loop. The code is visibly a debug scene rather than campaign/economy simulation. |
| ECS | `src/ECS/ECS.cpp`, `src/ECS/Manager.cpp` | Entity creation attaches Position, EntityType and Animation components. Manager implementation is empty in the audited file. |
| Simulation system | `src/ECS/System/TestTeleportingDeerSystem.cpp` | Explicitly test-only behavior randomly teleports deer; it is not worker AI, pathfinding or task dispatch. |
| In-game UI | `src/GUI/Ingame.cpp`, `src/GUI/MainMenu.cpp` | Provides real menu/HUD rendering and input handling, but the inspected path is SDL keyboard/mouse oriented and does not provide the required Xbox controller integration. |
| Rendering | `src/Rendering/Display.cpp`, `src/Rendering/Renderer.cpp` | Uses SDL2 window and SDL_Renderer APIs. This backend cannot be assumed to map to the existing native Xenos GPU backend; it needs a separate renderer/input abstraction or a deliberate port. |
| Localization | `src/Parsers/MlbFile.cpp`, `src/Game.cpp` | MLB text is parsed into wide strings. A Russian localization pipeline still needs encoding/font/glyph validation and UI layout tests; no complete Russian locale was verified by this audit. |

## Xenon portability assessment

### Candidate to reuse after isolation and tests

1. **Format knowledge and host-side parsers**: GM1/TGX/MLB and MAP preview parsing can be mined for verified structure details. The current Xbox repository already has independent decoders; compare behavior and test corpora before replacing anything.
2. **Asset metadata and entity animation tables**: inspect mappings and frame metadata as research references, not as authoritative gameplay behavior.
3. **Menu state and text-flow ideas**: selected UI logic may be adapted after removing SDL event/render dependencies.
4. **MIT-licensed source fragments**: import only narrowly scoped code with notices, pinned upstream commit, dependency audit and target-specific tests.

### Not portable as-is

- SDL2 display, renderer, input/event loop and window APIs.
- OpenAL audio path and FFmpeg/Bink playback stack.
- Desktop filesystem and command-line assumptions.
- EnTT and other C++ dependencies without pinned Xenon ABI/build verification.
- Existing build graph, which is not the current repository's pinned XSDK C-only CMake target.

### Missing before a playable port can be claimed

The inspected upstream does not supply a verified complete implementation of:
- building blueprint catalogue, rotated footprints and placement rules;
- authoritative terrain, occupancy, territory and adjacency checks;
- economy/resource costs, production, consumption and transaction timing;
- worker task assignment, path-to-site behavior and construction progression;
- complete building/unit lifecycle, combat and campaign simulation;
- authoritative save/load round-trip of active gameplay state.

The upstream `Building` and `World` implementations are direct counter-evidence to treating Sourcehold as a ready-made building/economy engine.

## Recommended integration strategy

**Do not replace the current Xbox target wholesale with Sourcehold. Do not copy the full upstream tree into the XEX target.**

1. Keep the existing pinned XSDK/XEX2 runtime and Xenos renderer as the platform foundation.
2. Establish an upstream-to-target module map at the audited commit. Start with parser/format differential tests on legally held MAP/GM1/TGX/MLB inputs.
3. Keep the existing Xbox MAP decoder unless Sourcehold demonstrates a measurable correctness advantage on the same fixtures.
4. Extract only platform-neutral code behind small interfaces. Keep SDL, OpenAL, FFmpeg, EnTT and desktop filesystem out of the first Xenon integration slice.
5. For gameplay, use Sourcehold only as a research reference until its missing simulation is implemented and independently validated against original Stronghold behavior.
6. Extend the existing gamepad router through a platform-neutral input interface; do not graft SDL keyboard/mouse event handling onto the Xbox runtime.
7. Add Russian localization only after the string table, glyph coverage and UI layout path are verified end-to-end.
8. Build each imported module with the pinned Xenon toolchain, then validate in Xenia and on physical Freeboot hardware. Host tests alone are not runtime acceptance.

## Decision

**Proceed with a selective Sourcehold-assisted port investigation, not a wholesale engine transplant.**

The MIT license and available C++ source are useful. The audited upstream is nevertheless early-stage and its central Building/World/Map gameplay paths contain explicit stubs, random debug rendering and test-only entity behavior. It cannot currently satisfy the project requirement to preserve the original Stronghold simulation.

The next concrete engineering unit should be a parser differential harness: same legally owned fixture → existing Xbox parser vs. Sourcehold parser → normalized structural comparison, with provenance and hashes kept private where required. No gameplay rules should be inferred from preview rendering or debug ECS behavior.


## Comparison against the current Xbox MAP pipeline

A follow-up read of the target repository's current `main` sources shows that the Xbox port already contains a more extensive bounded MAP-container path than the audited Sourcehold engine's `MapFile::LoadFromDisk()` path:

- `xbox360/map_decode.c` decodes the first preview section, applies bounded PKWARE decompression, reconstructs the RGB555 palette image and reports the CRC result.
- `xbox360/map_directory.c` parses the length-prefixed description/U-block sequence and section directory, validates the 100/150-slot directory variants, section ranges, duplicate IDs and overlapping payload ranges, and provides bounded section access/decompression.
- `xbox360/map_tiles.c` provides checked 80,400-element layer access and serialized tile-index coordinate mapping.
- `MAP_FORMAT_XBOX360.md` records the section catalogue and explicitly labels the gameplay loader as incomplete.

The Sourcehold engine's `src/Parsers/MapFile.cpp` inspected here validates the file magic and calls `ParsePreview()`; it is not a competing complete section-directory decoder. The separate `sourcehold/sourcehold-maps` project is the relevant upstream reference for the reverse-engineered MAP schema. Therefore, importing Sourcehold engine MAP parser code would add little value and risks regressing the target's stricter bounds/section handling.

**Revised decision:** do not port Sourcehold's `MapFile` parser into the Xbox target. Keep the existing Xbox MAP container/directory/tile modules as the primary implementation, and use `sourcehold-maps` plus legally held Stronghold 1 fixtures as an independent format-reference/differential oracle. Validate every section ID and semantic claim against Stronghold 1 data; do not assume Crusader-specific entries are identical.
