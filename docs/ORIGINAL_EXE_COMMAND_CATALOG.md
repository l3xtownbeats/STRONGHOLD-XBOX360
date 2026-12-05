# Original Stronghold EXE command-catalog audit

**Date:** 2026-12-05  
**Scope:** Read-only comparison and static-data inspection of the original Stronghold 2001 and Stronghold HD PC executables. This records identifiers embedded in the EXEs; it is not a recovered source-code API or a runtime ABI.

## Inputs and identity

| Input | Bytes | SHA-256 |
|---|---:|---|
| `Stronghold 2001/Stronghold.exe` | 2,352,416 | `03ab4f6078420f0e659e3ba30b030fe5cdd000ec1469ff11f104e05711bd79bd` |
| `Stronghold HD/Stronghold.exe` | 2,787,616 | `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` |

Both are PE32 / Intel i386 Windows GUI executables. The HD executable imports `DDRAW.dll!DirectDrawCreate` and Win32 APIs including USER32, KERNEL32, WINMM and WSOCK32. It is not a PowerPC/Xenon executable and cannot be used as the Xbox 360 `default.xex`.

## Verified string-catalog comparison

A byte-string scan of both executable images found the same 154 unique command-like identifiers:

- 87 `UC_BLD_*` identifiers.
- 67 `UC_MAP_*` identifiers.
- 0 identifiers present in only one executable in either family.

This is useful evidence that the HD and 2001 executables share the same visible editor-command vocabulary for these families. The identifiers appear to be editor/UI command labels (for example `UC_BLD_WOODCUTTER`, `UC_BLD_STOCKPILE`, `UC_MAP_WATER`, `UC_MAP_HEIGHT`); they are **not** proven numeric building IDs, placement function names, structure offsets, or a complete building catalogue. Do not bind these strings directly to the runtime `blueprint_id`.

### Building/editor command identifiers (87)

```text
UC_BLD_ARCHERY_TARGETS
UC_BLD_ARMOURER
UC_BLD_ARMOURY
UC_BLD_BAKER
UC_BLD_BALLISTA
UC_BLD_BARRACKS_STONE
UC_BLD_BARRACKS_WOOD
UC_BLD_BARRED_WINDOWS
UC_BLD_BATTERING_RAM
UC_BLD_BLACKSMITH
UC_BLD_BREWER
UC_BLD_CATAPULT
UC_BLD_CHURCHS
UC_BLD_CHURCH_1
UC_BLD_CHURCH_2
UC_BLD_CHURCH_3
UC_BLD_DUNKINGSTOOL
UC_BLD_DWELLING
UC_BLD_ENGINEER
UC_BLD_FAIR
UC_BLD_FARM_APPLE
UC_BLD_FARM_COWS
UC_BLD_FARM_HOPS
UC_BLD_FARM_HUNTER
UC_BLD_FARM_WHEAT
UC_BLD_FINGERPRESS
UC_BLD_FLETCHER
UC_BLD_FLOGGINGHORSE
UC_BLD_GALLOWS
UC_BLD_GARDEN_1
UC_BLD_GARDEN_2
UC_BLD_GARDEN_3
UC_BLD_GARDEN_4
UC_BLD_GARDEN_5
UC_BLD_GARDEN_6
UC_BLD_GARDEN_7
UC_BLD_GARDEN_8
UC_BLD_GARDEN_9
UC_BLD_GARDEN_10
UC_BLD_GARDEN_11
UC_BLD_GARDEN_12
UC_BLD_GRANARY
UC_BLD_GRANARY_KEEPS_ONLY
UC_BLD_HEALER
UC_BLD_HOUSE
UC_BLD_HOVEL
UC_BLD_INN
UC_BLD_IRONMINE
UC_BLD_JOUSTING
UC_BLD_LATRINES
UC_BLD_MANGONEL
UC_BLD_MAYPOLE
UC_BLD_MILL
UC_BLD_OIL_SMELTER
UC_BLD_OX_TETHER
UC_BLD_PARAPETS
UC_BLD_PITCH_DUGOUT
UC_BLD_POLETURNER
UC_BLD_PORTABLE_SHIELD
UC_BLD_POUR_OIL
UC_BLD_QUARRY
UC_BLD_RUINS1
UC_BLD_RUINS2
UC_BLD_RUINS3
UC_BLD_RUINS4
UC_BLD_RUINS5
UC_BLD_RUINS6
UC_BLD_RUINS7
UC_BLD_RUINS8
UC_BLD_RUINS9
UC_BLD_RUINS10
UC_BLD_RUINS11
UC_BLD_RUINS12
UC_BLD_RUINS13
UC_BLD_SIEGE_TOWER
UC_BLD_STABLES
UC_BLD_STAKE
UC_BLD_STOCKPILE
UC_BLD_STOCKS
UC_BLD_TANNER
UC_BLD_THUMBSCREW
UC_BLD_TRADEPOST
UC_BLD_TREBUCHET
UC_BLD_TROOP_TARGETS
UC_BLD_TUNNELER
UC_BLD_WELL
UC_BLD_WOODCUTTER
```

### Map-editor command identifiers (67)

```text
UC_MAP_ANIMAL
UC_MAP_BEACH
UC_MAP_BEAR
UC_MAP_BIGROCK1
UC_MAP_BIGROCK2
UC_MAP_BIGROCK3
UC_MAP_BIGROCK4
UC_MAP_BIGROCK5
UC_MAP_BIRCH
UC_MAP_BOULDERS
UC_MAP_BRUSH
UC_MAP_CHESTNUT
UC_MAP_CROW
UC_MAP_DEER
UC_MAP_DELETE
UC_MAP_DIRT
UC_MAP_EQUALIZE
UC_MAP_ESTUARY
UC_MAP_FEATURE
UC_MAP_FOAM
UC_MAP_FORD
UC_MAP_GAME
UC_MAP_GRASS
UC_MAP_HEIGHT
UC_MAP_HILL
UC_MAP_HI_PLAIN
UC_MAP_IRON
UC_MAP_KEEP1
UC_MAP_KEEP2
UC_MAP_KEEP3
UC_MAP_KEEP4
UC_MAP_KEEP5
UC_MAP_KEEP6
UC_MAP_KEEP7
UC_MAP_KEEP8
UC_MAP_LAND
UC_MAP_LANDTYPE
UC_MAP_LOWER
UC_MAP_MARSH
UC_MAP_MAX
UC_MAP_MID_PLAIN
UC_MAP_MIN
UC_MAP_MOUNTAIN
UC_MAP_OAK
UC_MAP_OBJ
UC_MAP_OIL
UC_MAP_PEBBLES
UC_MAP_PINE
UC_MAP_RABBIT
UC_MAP_RAISE
UC_MAP_RIPPLE
UC_MAP_RIVER
UC_MAP_ROCKS
UC_MAP_SEA
UC_MAP_SEAGULL
UC_MAP_SHALLOW
UC_MAP_SHRUB1A
UC_MAP_SHRUB1B
UC_MAP_SHRUB1C
UC_MAP_SHRUB1D
UC_MAP_SHRUB1E
UC_MAP_SHRUB2
UC_MAP_SIGNPOST
UC_MAP_SNAP
UC_MAP_STONES
UC_MAP_WATER
UC_MAP_WOLF
```

## New static-data finding: command descriptor records

The HD PE32 image was parsed by section, and each of the 154 `UC_BLD_*` / `UC_MAP_*` strings was searched for as a little-endian pointer in initialized `.data`:

- All 154 strings have exactly one pointer occurrence in `.data`.
- Those pointer fields fall into six contiguous runs plus one isolated record. Within each contiguous run, adjacent command pointers are exactly `0x1F0` (496) bytes apart.
- The pointer is consistently at record offset `+0x1EC`, i.e. the final DWORD of a 496-byte record.
- The six contiguous runs and the isolated record (file offsets) are:

| Records | First pointer offset | Last pointer offset |
|---:|---:|---:|
| 4 | `0x17398C` | `0x173F5C` |
| 37 | `0x17778C` | `0x17BD4C` |
| 23 | `0x17D67C` | `0x18011C` |
| 7 | `0x181C3C` | `0x1827DC` |
| 61 | `0x183F1C` | `0x18B35C` |
| 21 | `0x18C0EC` | `0x18E7AC` |
| 1 (isolated) | `0x18EB8C` | `0x18EB8C` |

The isolated record is `UC_BLD_GRANARY_KEEPS_ONLY`. The seven groups contain all 154 records (4 + 37 + 23 + 7 + 61 + 21 + 1).

Example: the `UC_MAP_WATER` pointer is stored at file offset `0x1846DC`; the preceding three DWORDs are `0xB4, 0x1F7, 0x90`. The `UC_BLD_WOODCUTTER` pointer is at `0x177D5C`; its preceding DWORDs differ. This establishes a repeated fixed-size descriptor layout and a direct string-pointer field, but the other fields have **not** been semantically identified. The gaps between runs also mean the 154 records must not be treated as one uninterrupted array.

This is a stronger static-data lead than the raw string list: the next reverse-engineering step is to identify code that indexes or walks these descriptor records, then determine whether their fields describe editor widgets, resource metadata, object templates, or some combination. Until that is proven, do not interpret `0x1F0` as a building footprint, object size, or runtime structure size, and do not infer numeric building IDs from the three preceding DWORDs.

## Record-tail fields: candidate editor-command namespace

The four DWORDs at record offsets `+0x1E0`, `+0x1E4`, `+0x1E8`, and `+0x1EC` are included in the reproducible audit output. Examples from the exact HD executable:

| Command | `+0x1E0` | `+0x1E4` | `+0x1E8` | `+0x1EC` |
|---|---:|---:|---:|---:|
| `UC_BLD_HOVEL` | `0x16` | `0x1F2` | `35` | pointer to `UC_BLD_HOVEL` |
| `UC_BLD_HOUSE` | `0xDD` | `0x20D` | `36` | pointer to `UC_BLD_HOUSE` |
| `UC_BLD_WOODCUTTER` | `0x21` | `0x204` | `38` | pointer to `UC_BLD_WOODCUTTER` |
| `UC_MAP_HEIGHT` | `0x86` | `0x1C8` | `140` | pointer to `UC_MAP_HEIGHT` |
| `UC_MAP_WATER` | `0xB4` | `0x1F7` | `144` | pointer to `UC_MAP_WATER` |
| `UC_BLD_GRANARY_KEEPS_ONLY` | `0x2D` | `0x1F0` | `234` | pointer to `UC_BLD_GRANARY_KEEPS_ONLY` |

A complete scan establishes that all **154 records have unique values at `+0x1E8`**; there are no collisions between the 87 `UC_BLD_*` and 67 `UC_MAP_*` entries. The values form coherent command-number ranges:

| Family | ID ranges | Count |
|---|---|---:|
| `UC_BLD_*` | 4–7, 35–71, 85–107, 121–127, 199–200, 220–232, 234 | 87 |
| `UC_MAP_*` | 140–198, 212–219 | 67 |

The ordering is semantically coherent: HOVEL=35, HOUSE=36, QUARRY=37, WOODCUTTER=38, then other building actions; MAP_HEIGHT=140, LANDTYPE=141, OBJ=142, ANIMAL=143, WATER=144, followed by map-editor commands. This strongly suggests a **shared editor/UI command-ordinal namespace**. It does **not** establish runtime building IDs or placement API IDs. The code consumer that proves the field's exact enum type has not yet been identified.

The final pair looks like a small on-screen anchor (for example HOVEL=(22,498), WATER=(180,503)); the first 56 pairs are coordinate-like point entries. This is consistent with the callback/record-layout evidence below, but the exact type and consumer remain unproven. These fields must not be used as world coordinates, atlas UVs, building footprints, or placement data.

## Descriptor-record internal layout and UI callback correlation

A field-by-field pass over all 154 records establishes this exact 496-byte shape:

| Offset | Size | Observed content |
|---|---:|---|
| `0x000–0x1BF` | 448 bytes | 56 pairs of little-endian `u32 x, u32 y` values |
| `0x1C0–0x1DF` | 32 bytes | 8 little-endian DWORD flag values |
| `0x1E0–0x1E7` | 8 bytes | final `u32 x, u32 y` anchor-like pair |
| `0x1E8–0x1EB` | 4 bytes | candidate editor-command ordinal |
| `0x1EC–0x1EF` | 4 bytes | PE32 VA of the matching `UC_*` string |

Aggregate observations over the 154 records:

- The 56-pair arrays contain 8,624 pairs total: 5,196 sentinel pairs `(0xFFFFFFFF, 0xFFFFFFFF)`, 2,180 default pairs `(1,1)`, and 1,248 other coordinate pairs.
- The non-sentinel/non-default pairs have observed X bounds 0–503 and Y bounds 0–564.
- All 1,232 DWORDs in the eight-word flag block are either 0 or 1 (1,117 ones, 115 zeros).
- The final anchor-like pairs have observed X bounds 5–609 and Y bounds 456–558.

These ranges and sentinels are consistent with UI geometry/hit-test or control-shape data in screen-space, not world tile coordinates. The exact interpretation of each pair and each flag remains unproven. The audit deliberately does not convert them to hitboxes or game-map footprints.

### Code-side stride correlation

The HD executable contains a UI callback registration at VA `0x550100`:

- It registers callback VA `0x48D8E0` with element/type value `0x6D` through registration helper `0x48C410`.
- The registration helper writes the callback pointer into the registration node at `+0x1C` and the associated context pointer at `+0x20`.
- In callback `0x48D8E0`, the first argument is used as a record base. The code passes a pointer at `record + 0x1CD` into a drawing/helper call, then advances the base by exactly `0x1F0` before processing the next record. It also uses an argument-relative pointer at `+0x186`, which falls within the first 448-byte point-pair area.
- The callback issues two render/helper sequences (with constants `0xAF` and `0xB0`) using this same 496-byte stepping pattern.

This is direct code evidence that a registered UI callback walks some 496-byte record type and accesses offsets that fall inside the layout found above. It materially strengthens the interpretation of these records as UI/control descriptors. **The callback's runtime first-argument source has not yet been traced back to the exact 154 `UC_*` record groups**, so the correlation is strong but not yet a complete data-pointer proof. Do not claim that the callback is a building-placement function.

The callback's registered context pointer (`0x641180`) is separately initialized from a `0x50)-byte UI-item descriptor list at `0x5B5170`; that list is not the 496-byte `UC_*` table. Treat the two structures as distinct until the remaining dispatch/source path is recovered.

## GM1 visual-resource audit

The user-provided Stronghold HD and Stronghold 2001 archives contain these relevant GM1 resources. Each pair below was extracted from both archives and SHA-256 compared; the files are byte-identical across the two supplied installations.

| GM1 resource | Bytes | SHA-256 | Header type | Image records |
|---|---:|---|---:|---:|
| `tile_buildings1.gm1` | 354,892 | `c33ab557a355364e9ae2e894273ef585100890116a20cfb294655ebf5bd51be0` | 3 | 442 |
| `tile_buildings2.gm1` | 1,350,916 | `999fe5c65f0e12e57f5c6c349dcfdb7bb3c4929401d5e04ae9ab3d3d6752ca11` | 3 | 1,175 |
| `mapedit_buttons.gm1` | 1,641,720 | `d73e33f598dab3a9990e928c28d954c7689d0c572d69650dd3c0799f61c14e7a` | 1 | 228 |
| `icons_front_end_builder.gm1` | 1,450,164 | `097dfd3fa3e6c4594938186537841a3c1c3a62bb7f70f8183d63686c9dbcf906` | 6 | 72 |

Independent header/table parsing of the Type-3 files validates all 136 object collections: 51 collections in `tile_buildings1.gm1` and 85 in `tile_buildings2.gm1`. Every collection starts with image part 0, declares a square part count, contains exactly that many image records, and has a contiguous 0..N-1 part sequence.

| Type-3 resource | Part-count histogram (parts per collection) |
|---|---|
| `tile_buildings1.gm1` | 1×27, 4×7, 9×3, 16×4, 25×7, 36×2, 49×1 |
| `tile_buildings2.gm1` | 1×6, 4×22, 9×18, 16×15, 25×18, 36×5, 49×1 |

The format's Type-3 groups are visual tile-object collections: each part contains a 30×16 diamond ground tile and may carry an RLE sprite overlay. The part grid is a **graphics storage/rendering layout**, not proof of the actual gameplay placement footprint. Runtime occupancy, entrance, terrain, and economic rules must still be recovered from the game engine.

The builder-front-end atlas contact sheet consists of shields, keeps, flags, doors, and hand cursors; it is not a catalogue of every construction footprint. The map-editor button atlas contains landscape/editor imagery. These resources are useful for renderer and asset-porting work, but do not by themselves resolve the semantics of the PE descriptor fields.

The new `tools/audit_gm1_tile_collections.py` validates Type-3 collection boundaries, declared square part counts, and per-group part sequencing without modifying or decoding the game assets. It emits deterministic JSON and rejects truncated or malformed records.

## External static-recompilation reference audit

A public project, [`phys-winner/pc_decomp_strhld`](https://github.com/phys-winner/pc_decomp_strhld), demonstrates a technically relevant route: it lifts selected original x86 Stronghold/Crusader executables into C with the pinned `pcrecomp` toolchain, then compiles the lifted engine for Android ARM64 and supplies a Win32 compatibility host. Its Stronghold HD input is pinned to SHA-256 `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede` (4,755,456 bytes).

**Compatibility check:** the user-provided HD executable audited here is SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` (2,787,616 bytes). The public project's current `config/compatibility.json` accepts four Stronghold HD input hashes, all normalized to `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede` (4,755,456 bytes); the user's `90436...` hash is not among them. Its `tools/lift.py` also verifies the pinned SHA-256 before lifting. The public project's function addresses, seed list, binary hooks, and generated code therefore cannot be transplanted directly.

The shared DLLs do match: the supplied `Mss32.dll` is SHA-256 `2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd`, and the supplied `binkw32.dll` is `ee68dcf51e8e3b482f9fb5ef617f44a2d9e970d03f3ed21fe26d40cd63c57a48`; both equal the static-recomp project's pinned inputs. These x86 DLLs are evidence of matching dependency versions, not runnable Xbox 360 binaries.

The external project's `android/host/original_construction.c` is specifically a host-side UI bridge for the pinned 4,755,456-byte engine: it preserves original construction-tab navigation, button hover, and tooltip/cost display by calling original guest functions. It is not a recovered standalone building-placement/economy implementation. The actual engine functions remain guest code. This is useful architectural evidence for preserving original game behavior, but it does not supply placement rules for the different executable audited here.

**Porting implication:** static lifting to C is a credible candidate architecture for the Xenon port, but it is not yet a build path for our supplied EXE. We first need a lifter that accepts this exact PE32 image (or a verified, hash-pinned normalization to a compatible engine), then a Xenon/PPC compilation and Win32/DirectDraw/Miles host layer. The ARM64 project does not produce an Xbox 360 XEX and cannot be treated as one.

## PowerPC code-generation feasibility probe

The available Clang/LLVM installation was tested with a small freestanding C function using:

```sh
clang --target=powerpc-unknown-elf -mcpu=970 -mbig-endian -m32 -O2 \
  -ffreestanding -fno-stack-protector -c probe.c -o probe.o
```

The compiler produced a valid **ELF32 big-endian PowerPC** relocatable object (`e_machine=20`). This confirms that a local LLVM backend can emit baseline PPC32 big-endian code. It does not confirm the Xenon instruction set, VMX128, Xbox 360 calling convention, runtime imports, XEX2 linking, Freeboot execution, or game correctness. The probe's `-mcpu=970` setting is a generic PowerPC code-generation baseline, not a claim that Xenon is a 970 CPU.

Remill is relevant as an instruction-lifting component: it documents x86/AMD64-to-LLVM-bitcode lifting, its current source tree includes a PPC architecture implementation and tests, and its release history records PPC support. Remill by itself is not a turnkey x86 Windows PE-to-Xbox 360 translator; its documented design defers memory and some control-flow semantics to downstream tools/runtime code. The required PE loader, function/CFG recovery, Win32 HLE, DirectDraw/video, Miles/Bink compatibility, Xenon ABI and XEX packaging remain separate engineering tasks.

The reproducible backend smoke test is `tools/verify_ppc_codegen.py`. A successful result is explicitly a compiler-backend check, not an XEX or console test.

## Reproducible audit tool

`tools/audit_exe_command_records.py` parses a PE32 image using only the Python standard library, finds the 154 `UC_BLD_*`/`UC_MAP_*` strings, verifies that each has exactly one pointer in `.data`, checks the fixed record/pointer offsets, and emits deterministic JSON including the complete 496-byte layout, point-pair and flag summaries, candidate editor command ordinals, duplicate/range summaries, record-tail DWORDs, and all seven groups. Run:

```sh
python tools/audit_exe_command_records.py /path/to/Stronghold.exe --output command-record-audit.json
```

The script was run against the private HD executable and returned 154 tokens, 154 unique pointer records, 154 unique candidate editor-command ordinals, 8,624 point pairs (5,196 sentinel / 2,180 default / 1,248 non-default), and groups of 4, 37, 23, 7, 61, 21, and 1 records. `tools/audit_gm1_tile_collections.py` verifies the two Type-3 visual-resource files and their 136 groups. `tools/verify_ppc_codegen.py` verifies the local Clang ELF32 big-endian PPC output. No proprietary executable or game asset is committed.

## Consequences for Native Building System V1

1. Treat `+0x1E8` as a candidate editor-command ordinal namespace, not as the runtime building/object ID. Locate its code consumer before binding it to native game APIs.
2. Use the string list as a vocabulary/checklist for building and map-editor feature coverage, not as the authoritative runtime blueprint registry.
3. Treat the 496-byte records as a likely UI/control-descriptor structure based on the 56 coordinate pairs, eight binary flag words, anchor pair and matching callback stride. The callback's first-argument source is still untraced; do not promote the structure to a game-world/building runtime ABI.
4. Recover numeric object/building IDs and placement semantics separately from editor-command ordinals and visual GM1 collection indices.
5. For each candidate building, establish the original footprint, rotation behavior, occupied-tile rules, terrain restrictions, resource cost, worker/construction behavior, and placement reason codes before enabling placement.
6. Keep the existing fail-closed `world_placement` and `validated_build_order` callbacks. No guessed terrain, water, slope, footprint, occupancy, or cost rules may be promoted to production behavior.
7. The matching token sets do not prove that the two executables are binary-compatible or that HD-only runtime changes are absent.

## Reproducibility

The identifiers were collected from the two user-provided RAR source archives after extracting only the executable members, then scanning ASCII strings and comparing the sorted unique `UC_BLD_*` and `UC_MAP_*` sets. The pointer/record-layout finding was checked against the HD PE section map and little-endian pointer occurrences in its initialized `.data` section. The standard-library audit script was executed against the private HD EXE and verified all 154 unique pointers, 154 unique candidate ordinals, the point-pair/flag field pattern, and seven groups. The callback correlation was checked against the disassembly at `0x550100`, `0x48C410`, and `0x48D8E0`; the callback's actual array base remains unresolved. The Type-3 GM1 audit was executed against both private HD visual-resource files; the same resource members were extracted from the Stronghold 2001 archive and matched byte-for-byte. The PPC backend probe emitted an ELF32 MSB PowerPC object. The archive containers and executable/GM1 members remain private inputs; no proprietary binary or game asset is committed here.
