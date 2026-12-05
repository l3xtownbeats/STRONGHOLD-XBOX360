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

## Record-tail fields: verified values, semantics unresolved

The four DWORDs at record offsets `+0x1E0`, `+0x1E4`, `+0x1E8`, and `+0x1EC` are now included in the reproducible audit output. Examples from the exact HD executable:

| Command | `+0x1E0` | `+0x1E4` | `+0x1E8` | `+0x1EC` |
|---|---:|---:|---:|---:|
| `UC_BLD_HOVEL` | `0x16` | `0x1F2` | `0x23` | pointer to `UC_BLD_HOVEL` |
| `UC_BLD_HOUSE` | `0xDD` | `0x20D` | `0x24` | pointer to `UC_BLD_HOUSE` |
| `UC_BLD_WOODCUTTER` | `0x21` | `0x204` | `0x26` | pointer to `UC_BLD_WOODCUTTER` |
| `UC_MAP_HEIGHT` | `0x86` | `0x1C8` | `0x8C` | pointer to `UC_MAP_HEIGHT` |
| `UC_MAP_WATER` | `0xB4` | `0x1F7` | `0x90` | pointer to `UC_MAP_WATER` |
| `UC_BLD_GRANARY_KEEPS_ONLY` | `0x2D` | `0x1F0` | `0xEA` | pointer to `UC_BLD_GRANARY_KEEPS_ONLY` |

The first two values are within the coordinate range of a 512-pixel atlas and may be editor-icon coordinates; the third value is an ordinal-like small integer. These are **hypotheses only**. No image/atlas cross-reference or code consumer has yet established their meanings. Do not treat these values as world coordinates, building IDs, footprints, or placement data.

## External static-recompilation reference audit

A public project, [`phys-winner/pc_decomp_strhld`](https://github.com/phys-winner/pc_decomp_strhld), demonstrates a technically relevant route: it lifts selected original x86 Stronghold/Crusader executables into C with the pinned `pcrecomp` toolchain, then compiles the lifted engine for Android ARM64 and supplies a Win32 compatibility host. Its Stronghold HD input is pinned to SHA-256 `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede` (4,755,456 bytes).

**Compatibility check:** the user-provided HD executable audited here is SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` (2,787,616 bytes). It is not one of the public project's accepted Stronghold HD hashes or normalization inputs. Therefore its function addresses, seed list, binary hooks, and generated code cannot be transplanted directly.

The external project's `android/host/original_construction.c` is specifically a host-side UI bridge for the pinned 4,755,456-byte engine: it preserves original construction-tab navigation, button hover, and tooltip/cost display by calling original guest functions. It is not a recovered standalone building-placement/economy implementation. The actual engine functions remain guest code. This is useful architectural evidence for preserving original game behavior, but it does not supply placement rules for the different executable audited here.

**Porting implication:** static lifting to C is a credible candidate architecture for the Xenon port, but it is not yet a build path for our supplied EXE. We first need a lifter that accepts this exact PE32 image (or a verified, hash-pinned normalization to a compatible engine), then a Xenon/PPC compilation and Win32/DirectDraw/Miles host layer. The ARM64 project does not produce an Xbox 360 XEX and cannot be treated as one.

## Reproducible audit tool

`tools/audit_exe_command_records.py` parses a PE32 image using only the Python standard library, finds the 154 `UC_BLD_*`/`UC_MAP_*` strings, verifies that each has exactly one pointer in `.data`, checks the fixed record/pointer offsets, and emits deterministic JSON including each record's tail DWORDs and all seven groups. Run:

```sh
python tools/audit_exe_command_records.py /path/to/Stronghold.exe --output command-record-audit.json
```

The script was run against the private HD executable and returned 154 tokens, 154 unique pointer records, and groups of 4, 37, 23, 7, 61, 21, and 1 records. No proprietary executable or game asset is committed.

## Consequences for Native Building System V1

1. Use the string list as a vocabulary/checklist for building and map-editor feature coverage, not as the authoritative runtime blueprint registry.
2. Use the 496-byte descriptor records as a reverse-engineering target only; their semantics and runtime consumers remain unproven.
3. Recover numeric object/building IDs and placement semantics separately from executable data/code references and real MAP/GM1 evidence.
4. For each candidate building, establish the original footprint, rotation behavior, occupied-tile rules, terrain restrictions, resource cost, worker/construction behavior, and placement reason codes before enabling placement.
5. Keep the existing fail-closed `world_placement` and `validated_build_order` callbacks. No guessed terrain, water, slope, footprint, occupancy, or cost rules may be promoted to production behavior.
6. The matching token sets do not prove that the two executables are binary-compatible or that HD-only runtime changes are absent.

## Reproducibility

The identifiers were collected from the two user-provided RAR source archives after extracting only the executable members, then scanning ASCII strings and comparing the sorted unique `UC_BLD_*` and `UC_MAP_*` sets. The pointer/record-layout finding was checked against the HD PE section map and little-endian pointer occurrences in its initialized `.data` section. The standard-library audit script was executed against the private HD EXE and verified all 154 unique pointers and seven groups. The archive containers and executable members remain private inputs; no proprietary binary or game asset is committed here.
