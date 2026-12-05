

## REV.11 arithmetic corrections (2026-12-03)

The latest CI cross-check is run `47081760834` at repository revision `4c09819d0314c594d278e4a3b615f9a5d0cbece0`.

### MAP geometry is a diamond, not a 400×201 rectangle

The native `map_tiles.c` coordinate transform serializes 400 rows of lengths 2,4,...,400,400,...,2, totaling 80,400 entries. It maps these entries to 80,400 odd-parity positions in a 401×401 screen lattice. CI reports 80,000 valid pairs for each of the two diagonal offsets and 160,000 total pairs per map. The 400×201 rectangular algebra does not describe this coordinate transform; its rectangular pair prediction is 160,199, not 160,000. Do not promote `w=400,h=201` as the engine's map geometry.

### GM1 header bytes are not part of the payload-offset span

The 16-byte Image Header records form a separate array in the GM1 file, located before the payload data area. The per-entry offset and size arrays address payload bytes after this header array. In the inspected 512-entry file, the 511 adjacent payload-offset differences equal the corresponding entry sizes; the last entry ends at byte 348,888 relative to data start. Hence:

- payload data start = 88 + 5,120 + 8×512 + 16×512 = 17,496;
- total payload span = sum(entry_size) = max(entry_offset + entry_size) = 348,888;
- total file size = 17,496 + 348,888 = 366,384.

The average payload span is 681.421875 bytes. The 16-byte image headers are already included in the 17,496-byte pre-payload area; subtracting 16 from every payload span would double-count the headers. Use separate terms for payload span/size and image-header table bytes.

### Interpretation boundary

Sourcehold's overview describes 1001 as a drawing cache, 1036 as terrain roughness/patch data, and 1037 as earth/sand/grass texture data in SHC. It also cautions that most semantics reflect Crusader and may differ in Stronghold 1. This is strong cross-reference evidence for the broad M1 working model, not a definitive Stronghold 1 semantic map.

The T1 direct-index test rejects M2 (LE unique-in-range 2.422907%; BE 0.440529%). T6's OR-of-powers-of-two check is tautological for an 8-bit value and cannot establish bitfield semantics. T7 establishes spatial correlation, strongest for bit 1, but does not distinguish bit flags from a spatially coherent categorical texture. M3 remains unconfirmed. No per-bit meanings or GM1 mapping are assigned.


## REV.74 — upstream source pin and license boundary (2026-12-04)

The following upstream references are pinned in `SOURCE_LOCK.json` and are research inputs, not runtime dependencies:

| Project | Pinned revision | License | Allowed use in this port |
|---|---|---|---|
| [Sourcehold](https://github.com/sourcehold/Sourcehold) | `779cc325103148eb85f1ae16790c196d50d5059e` | MIT | Stronghold (2001) logic and file-format reference. Reimplement required algorithms behind the native Xbox 360 interfaces; do not bring SDL2/OpenAL/FFmpeg desktop runtime dependencies into XEX. Preserve MIT notices if substantial code is copied. |
| [sourcehold-maps](https://github.com/sourcehold/sourcehold-maps) | `4f54a802b622180aab99e2767d8f27b723429def` | GPL-3.0 | MAP container, preview, and coordinate research. Its Crusader-derived semantic labels remain hypotheses until checked against original Stronghold 1 evidence. Any code copied into this GPL-3.0 port must retain GPL obligations and notices. |
| [Gm1KonverterCrossPlatform](https://github.com/PodeCaradox/Gm1KonverterCrossPlatform) | `8402c8ddd232739052ef1de059a031a7b59fdc90` | MIT | Independent GM1/TGX pixel oracle and format reference. Prefer executing the pinned Core project as an oracle; keep its desktop UI/runtime out of XEX. |
| [OpenSHC](https://github.com/sourcehold/OpenSHC) | `40cbb1cb78a5d1631d2d971ae26f32fe813688e8` | GPL-3.0 | Comparative Crusader research for algorithms and behavior only. Its hooked DLL/runtime architecture is not copied into the native Stronghold 1 XEX. Verify each mechanic against Stronghold 1 before adopting it. |

### Implementation decision

Use Sourcehold as the primary game-logic reference because it targets Stronghold (2001), sourcehold-maps for MAP structure and coordinate cross-checks, the MIT GM1 Core as an executable differential oracle, and OpenSHC only as a secondary comparative source for mechanics absent from Sourcehold. No upstream code is represented as integrated merely because it is pinned. Each future ported subsystem must carry a source/commit/license note, a host fixture, and a native-interface boundary. Original Stronghold assets remain private bake inputs and are not replaced by Crusader or synthetic data.


## REV.75 — verified Sourcehold implementation boundary (2026-12-05)

The pinned upstream was independently resolved and fetched from **`sourcehold/Sourcehold`** at the exact locked commit `779cc325103148eb85f1ae16790c196d50d5059e` (commit message: `Update README.md`; tree `a30b15c007f949c280a5b5a2b30547bbc35ff6dd`). This confirms the repository identity and pin; the earlier shorthand must not be interpreted as a complete engine implementation.

A direct source inspection establishes important limits:

- Root `CMakeLists.txt` builds a desktop executable and links `Rendering`, `ECS`, `System`, `Audio`, `GUI`, `Events`, `Parsers`, `cxxopts`, and `Threads::Threads`. `src/CMakeLists.txt` explicitly adds `SDL` and `FFMPEG` subtrees. These are not an Xbox 360-ready runtime and must not be linked wholesale into XEX.
- `src/Building.cpp` contains empty `Preview()` and `Render()` bodies; `CoordToGlobalIndex()` and `CoordToLocalIndex()` return zero. `CanWalkOn()` depends on the latter. These functions are not valid gameplay implementations to transplant or treat as behavioral oracles.
- The root CMake file itself labels a set of game source files as still hidden in the build structure. Therefore the pinned project is a useful Stronghold-2001 reference and partial reimplementation, not a complete, production-ready engine.

**Port decision:** do not bulk-import this project or wire its incomplete Building methods into the Xbox runtime. Next source-port candidates must be selected by inspecting concrete parser/game modules and their fixtures, then ported behind existing Xbox-native interfaces with host tests. Each candidate must pass a Stronghold 1 asset-backed fixture before integration. No runtime/gameplay completion is claimed by this audit.
