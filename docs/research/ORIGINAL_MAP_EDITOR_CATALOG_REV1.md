# Original Stronghold map-editor catalog — REV.1

**Research date:** 2026-12-05  
**Source:** user-provided `Stronghold 2001.rar`, extracted working copy only  
**Executable:** `Stronghold.exe`, 2,352,416 bytes  
**Executable SHA-256:** `03ab4f6078420f0e659e3ba30b030fe5cdd000ec1469ff11f104e05711bd79bd`  
**Format:** PE32 / Intel i386; image base `0x00400000`; four PE sections.

## What was recovered

A read-only inspection of the original PC executable's `.rdata` and `.data` sections found **67 distinct `UC_MAP_*` labels**. Each label has exactly one pointer reference in `.data`. The extractor records:
- the label and its virtual address;
- the pointer-slot virtual address;
- the three preceding DWORDs, retained as opaque metadata.

The third DWORD has 67 unique observed values spanning `0x8c` through `0xdb`; values `0xc7`–`0xd3` are absent. This is recorded as raw evidence only; it is **not** named an enum, MAP section ID, GM1 index, object ID, or gameplay flag without a code-path proof.

## Recovered labels

The executable contains these editor/control vocabulary labels:

```text
UC_MAP_HEIGHT
UC_MAP_LANDTYPE
UC_MAP_OBJ
UC_MAP_ANIMAL
UC_MAP_WATER
UC_MAP_FEATURE
UC_MAP_GAME
UC_MAP_BRUSH
UC_MAP_SNAP
UC_MAP_DELETE
UC_MAP_RAISE
UC_MAP_LOWER
UC_MAP_MIN
UC_MAP_MAX
UC_MAP_EQUALIZE
UC_MAP_MOUNTAIN
UC_MAP_HILL
UC_MAP_MID_PLAIN
UC_MAP_HI_PLAIN
UC_MAP_LAND
UC_MAP_GRASS
UC_MAP_ROCKS
UC_MAP_PEBBLES
UC_MAP_BOULDERS
UC_MAP_IRON
UC_MAP_DIRT
UC_MAP_STONES
UC_MAP_CHESTNUT
UC_MAP_OAK
UC_MAP_PINE
UC_MAP_BIRCH
UC_MAP_SHRUB1A
UC_MAP_SHRUB1B
UC_MAP_SHRUB1C
UC_MAP_SHRUB1D
UC_MAP_SHRUB1E
UC_MAP_SHRUB2
UC_MAP_DEER
UC_MAP_WOLF
UC_MAP_RABBIT
UC_MAP_BEAR
UC_MAP_SEAGULL
UC_MAP_CROW
UC_MAP_SEA
UC_MAP_SHALLOW
UC_MAP_BEACH
UC_MAP_MARSH
UC_MAP_OIL
UC_MAP_RIVER
UC_MAP_FORD
UC_MAP_FOAM
UC_MAP_RIPPLE
UC_MAP_ESTUARY
UC_MAP_SIGNPOST
UC_MAP_BIGROCK1
UC_MAP_BIGROCK2
UC_MAP_BIGROCK3
UC_MAP_BIGROCK4
UC_MAP_BIGROCK5
UC_MAP_KEEP1
UC_MAP_KEEP2
UC_MAP_KEEP3
UC_MAP_KEEP4
UC_MAP_KEEP5
UC_MAP_KEEP6
UC_MAP_KEEP7
UC_MAP_KEEP8
```

These names provide original-executable evidence for the map editor's vocabulary: height/land-type controls, terrain classes, water features, vegetation, animals, rocks, signposts, and keep variants. They do not prove which serialized MAP section stores each class or how the renderer resolves it.

## Opaque record example

For `UC_MAP_LANDTYPE`, the pointer record is located at virtual address `0x0058010c`; the preceding DWORDs are:

```text
0x00000086 0x000001f7 0x0000008d
```

For `UC_MAP_HEIGHT`, the pointer record is at `0x0057ff1c`; the preceding DWORDs are:

```text
0x00000086 0x000001c8 0x0000008c
```

No interpretation is assigned to these values. The extractor preserves them so future code/data cross-reference work can be reproduced without guessing.

## Reproduction

The executable is not committed to the public repository. Keep it in a private working directory and run:

```sh
python3 tools/research/extract_map_editor_catalog.py \
  /path/to/Stronghold.exe \
  --output original_map_editor_catalog.json
```

The default mode requires the exact executable SHA-256 above. `--allow-unpinned` is reserved for controlled analysis of a different binary and marks the report as unpinned.

Host tests:

```sh
python3 -m unittest tools.tests.test_extract_map_editor_catalog
```


## Preliminary executable code-reference leads

A separate read-only `objdump -d -Mintel` pass over the same pinned PE32 image found direct immediate references to the decimal section-number candidates 1001–1003:

| Candidate value | Code virtual addresses | Observed instruction form |
|---:|---|---|
| 1001 (`0x3e9`) | `0x00492d32`, `0x004b2c6d` | `cmp esi,0x3e9`; `cmp edx,0x3e9` |
| 1002 (`0x3ea`) | `0x00437310`, `0x00459579`, `0x0048e4f6`, `0x0048eed1`, `0x0054b7cf` | direct `push` / `cmp` operands |
| 1003 (`0x3eb`) | `0x00538a42` | `mov edx,0x3eb` |

These are **candidate section-dispatch leads**, not semantic conclusions. In particular, the presence of a constant in a code instruction does not by itself prove what the section stores or how it affects rendering. The next reverse-engineering pass must follow each branch/call into its caller/callee, establish argument meaning and buffer layout, and correlate the result against decoded original MAP data. No direct immediate reference to 1036 (`0x40c`) or 1037 (`0x40d`) was found in the initial textual disassembly search; this absence is not proof those sections are unused, because table-driven or generic section handling may exist.

## Explicit limits / next integration gate

This is **not** a MAP-section decoder, GM1 lookup table, placement validator, or gameplay integration. It does not identify the original game functions that read/write the MAP fields. The original executable is x86 PC code and is not an Xbox 360 runtime.

Next, correlate these editor labels with the actual MAP serialization path by tracing the original executable's editor save/load routines and/or by performing isolated edits in the original Stronghold editor, saving baseline/edited MAP pairs, and comparing all candidate sections. Until that is done:
- do not assign sections 1002/1003/1005/1036/1037 to the labels;
- do not translate the opaque DWORDs into GM1 indices;
- do not implement guessed terrain, water, height, object, or building-footprint rules;
- keep native placement callbacks fail-closed.
