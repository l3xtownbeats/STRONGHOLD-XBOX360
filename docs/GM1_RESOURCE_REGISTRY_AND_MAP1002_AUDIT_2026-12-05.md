# Stronghold GM1 Registry and MAP 1002 Crosswalk Audit

Date: 2026-12-05  
Scope: read-only analysis of the original PC and HD executables plus the supplied GM1/MAP archives. No game asset payloads or executables are committed.

## 1. Executable identities

| Build input | Archive SHA-256 | Executable size | Executable SHA-256 |
|---|---|---:|---|
| `Stronghold 2001.rar` | `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95` | 2,352,416 | `03ab4f6078420f0e659e3ba30b030fe5cdd000ec1469ff11f104e05711bd79bd` |
| `Stronghold HD.rar` | `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82` | 2,787,616 | `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` |

These are the exact executables extracted from the two named RAR archives. Other installer/repack executable variants have not been compared in this audit.

## 2. Static GM1 registry evidence

Both executables contain the same ordered table of 80-byte records.

| Evidence | Stronghold 2001 | Stronghold HD |
|---|---:|---:|
| Table virtual address | `0x635490` | `0x639710` |
| Table file offset | `0x235490` | `0x239710` |
| Initializer call site | `0x52D35B` | `0x530BD1` |
| Registry initializer | `0x446A80` | `0x448A30` |
| Per-entry loader | `0x4467E0` | `0x448790` |
| `gm1` extension string | `0x553CB8` | `0x557EA8` |
| `null` terminator string | `0x553CBC` | `0x557EAC` |

The call sites pass the respective table base to the initializer. The initializer walks records at a `0x50` (80-byte) stride, stops at the exact `null` sentinel, and invokes the per-entry loader for each preceding record. The loader references the `gm1` extension. This is the executable-backed GM1 registry path, not a guessed ordering based on directory enumeration.

Verified structure:

- 189 processed registry entries, followed by the `null` sentinel at slot 189.
- 10 `tile_null` placeholder entries. They have no matching `tile_null.gm1` payload and contribute zero records to the cumulative record base.
- 179 file-backed registry names match 179 GM1 files in the main `gm/` directory in both archives.
- All 180 main GM1 filenames are present in both archives. The only main-GM1 size/CRC difference is `interface_buttons.gm1`: 88 records in Stronghold 2001 versus 90 in Stronghold HD.
- `interface_buttons` is registry slot 44. Therefore the cumulative global record bases after slot 44 differ by two between builds. The CSV records separate original and HD counts and offsets; do not reuse one edition's later offsets for the other.
- The six GM1 files referenced by MAP section 1002 have identical size and CRC in both archives. Their crosswalk ranges are consequently identical across the two builds.
- The original archive contains 19 additional GM1 files under the separate Super Castle Attack content; these are not part of this base registry.
- `font_stronghold.gm1` exists in both archives with 477 records but is not in this registry table. This does **not** prove it is unused or not loaded through another path.

The complete ordered table, original/HD record counts, GM1 types, and edition-specific cumulative record ranges are in [GM1_RESOURCE_REGISTRY_2001.csv](GM1_RESOURCE_REGISTRY_2001.csv).

## 3. MAP section 1002 crosswalk

The 63 original MAP files were decoded read-only. Each contains 80,400 serialized cells, for 5,065,200 cells total.

Using the executable registry order and cumulative GM1 **record** counts (not collection/group counts), the section 1002 values produce:

- 984 distinct values across the corpus.
- Minimum 0; maximum 6,421.
- 0 values outside the registered record ranges.
- All referenced values resolve to six tile-related GM1 resources.

| Registry slot | GM1 file | Type | Global record range | Referenced local records | Distinct referenced records |
|---:|---|---:|---:|---|---:|
| 1 | `tile_land8.gm1` | 3 | 0–511 | 0–508 | 47 |
| 2 | `tile_chevrons.gm1` | 5 | 512–1,023 | 1–511 | 511 |
| 4 | `tile_sea8.gm1` | 3 | 1,024–2,083 | 0–673 | 349 |
| 8 | `tile_cliffs.gm1` | 5 | 5,717–5,765 | 1–31 | 31 |
| 11 | `tile_land3.gm1` | 3 | 5,838–6,152 | 10–45 | 15 |
| 14 | `tile_goods.gm1` | 3 | 6,215–7,246 | 176–206 | 31 |

The maximum observed MAP value, 6,421, resolves to record 206 of `tile_goods.gm1`. No MAP 1002 value resolves into a non-tile resource in this corpus.

This is strong evidence that section 1002 stores a global GM1 record reference. It is not yet a final gameplay-semantic proof: the executable read path for section 1002 still needs to be traced, and the crosswalk must pass an offline render comparison against the original MAP preview before it is wired into the runtime.

Important decoder detail: 87 of the distinct referenced `tile_sea8` records and 23 of the distinct referenced `tile_goods` records have nonzero `part` values. A renderer must preserve GM1 part/group metadata and offsets; it must not treat every referenced record as an independent collection or flatten the table to collection ordinals.

A read-only implementation of this crosswalk is now available at `tools/research/gm1_registry_crosswalk.py`. It accepts an extracted raw section-1002 payload and the edition-specific CSV registry; it does not parse the MAP container or claim final field semantics.

Section 1001 remains separate. The earlier direct section-1001-to-GM1-index hypothesis was disproved and is not reused here.

## 4. Type-5 uncompressed GM1 layout

The MAP 1002 crosswalk references type-5 files `tile_chevrons.gm1` and `tile_cliffs.gm1`, so their payload layout must be decoded correctly.

The pinned MIT reference `PodeCaradox/Gm1KonverterCrossPlatform` at commit `8402c8ddd232739052ef1de059a031a7b59fdc90` documents type 5 as ARGB1555 with a header height seven pixels larger than the stored image data. Its image buffer starts zeroed; only stored pixels are read, leaving the seven trailing rows transparent.

Empirical audit of all 697 type-5 records in the four supplied files:

| File | Records | Stored-size rule | Mismatches |
|---|---:|---|---:|
| `tile_chevrons.gm1` | 512 | `width * (height - 7) * 2` | 0 |
| `tile_cliffs.gm1` | 49 | same | 0 |
| `tile_walls.gm1` | 72 | same | 0 |
| `tile_rocks_chevrons.gm1` | 64 | same | 0 |
| **Total** | **697** | | **0** |

All stored pixels in these four files have the ARGB1555 alpha bit set. The seven omitted rows remain transparent.

The host GM1 decoder now:
- converts ARGB1555 alpha from bit 15 rather than forcing every pixel opaque;
- decodes type 5 using `height - 7` stored rows into the full header-sized canvas;
- leaves the seven omitted rows transparent;
- keeps type 7 full-height.

A deterministic host regression was added at `xbox360/tests/test_gm1_misc_decode.c` and wired into Fast Track. This decoder remains host-side asset tooling; it is not linked into the Xbox title runtime.

## 5. Next acceptance steps

1. Get the new MAP-probe and type-5 decoder regressions green in CI.
2. Build an offline section-1002 renderer using the global registry crosswalk, including type-3 part offsets/TGX overlays and type-5 images.
3. Compare the rendered result against the original MAP preview for multiple maps. Keep the mapping diagnostic-only until the visual comparison is reproducible.
4. Trace the retail executable's section-1002 consumer to confirm the exact field semantics.
5. Only then add a runtime adapter; no invented terrain or gameplay rules.

No GitHub Release is produced by this work. Intermediate pre-release publishing remains disabled; the final v1.0 release job is still gated on full-project acceptance.


## 6. Runtime crosswalk module (2026-12-05)

The audited six-resource record ranges are now represented by the bounded native
lookup in `xbox360/map_gm1_crosswalk.c`. It resolves a section-1002 global
record ID to a resource enum and a zero-based local record index. Gaps between
the six ranges are rejected; IDs are never clamped or masked. The module is
linked into the production Xenon target and has boundary/gap regression tests
in both CI workflows.

This is deliberately a data-identity primitive only. It does not yet load all
six files, reconstruct their multipart render objects, prove the complete
section-1002 consumer semantics, or generate map UVs. Runtime rendering remains
gated on the offline pixel comparison and retail executable trace described
above.

## 7. Runtime payload audit correction (2026-12-05)

A code review of the six-resource startup integrity pass found that it had
incorrectly attempted to decode all six resources through the type-3 diamond
and multipart-TGX APIs. The audited registry contains four type-3 resources
and two type-5 resources (tile_chevrons.gm1, tile_cliffs.gm1). Type 5 is
ARGB1555 with seven omitted transparent rows; it must not be sent through the
type-3 collection decoder.

The runtime audit now checks the GM1 entry count and type from the validated
header, then selects the matching payload path:
- Type 3: decode the complete RGB555 diamond tileset and multipart TGX
  collections, requiring the expected record count.
- Type 5: decode every record through stronghold_gm1_decode_image, requiring
  all records to decode and the expected count to match.

The audit releases each resource before opening the next one. This correction
prevents a guaranteed false failure for the two type-5 resources; it does not
claim a successful physical-console run. CI and on-device startup logs remain
the acceptance evidence.


## 8. MAP-lattice scene assembly (2026-12-05)

The CPU pipeline now has an explicit scene-record stage after GM1 record binding
and local multipart-rectangle validation:

`MAP 1002 draw command -> GM1 record binding -> validated local part rectangle
-> MAP-lattice scene record`.

`xbox360/map_gm1_scene.c` resolves each command's serialized index through the
exhaustively tested 80,400-cell MAP coordinate mapping. It verifies that the
tile anchor carried by the draw command agrees with that mapping, then records
the corresponding `lattice_x/lattice_y`, source rectangle, GM1 collection/part
identity, and serialized painter order. Input order must be strictly increasing;
duplicate or descending source indices are rejected. The complete input is
preflighted before output is written.

The scene adapter is linked into the Xenon title and invoked by the runtime
GM1 binding path. Its regression is included in both native asset and Fast
Track CI workflows.

This is a deterministic scene-data assembly milestone, not a finished renderer.
The lattice coordinates are not converted to screen pixels, world elevation,
or camera space. No terrain heights, object origins, perspective, or draw
offsets are inferred. Offline pixel comparison against original MAP previews
and tracing the retail section-1002 consumer remain mandatory before claiming
final MAP semantics or enabling a production terrain renderer.
