# Stronghold HD source candidate and MAP corpus preflight

**Date:** 2026-12-05  
**Status:** current Library archive is an UN-PINNED candidate; the existing source lock is unchanged.  
**Scope:** read-only extraction, SHA-256 identity, file-tree comparison, and structural MAP directory preflight. No game archive or payload was modified or committed.

## 1. Exact source identities

| Input | Bytes | SHA-256 | Status |
|---|---:|---|---|
| Stronghold 2001.rar in the user's Library | 91,185,404 | 8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95 | Matches the previously recorded original archive lock |
| Current Stronghold HD.rar in the user's Library | 132,672,590 | 6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82 | UN-PINNED candidate |

The existing audit document records a different earlier HD archive: 102,000,652 bytes, SHA-256 0307d70549c3dd84aa90d0dc28cf0d7536d77daa69d65dda016b1313845aa54e. The current 132,672,590-byte Library object is not byte-identical to that recorded archive. The prior source record is retained as historical evidence; this report does not silently replace it.

SOURCE_LOCK.json remains unchanged. The current HD candidate must be deliberately approved and pinned in the private asset source before it can be treated as the authoritative build input or mounted into CI.

## 2. Extraction and tree comparison

Both archives were extracted into separate working directories using libarchive. Extraction completed without a reported archive/decompression error.

| Inventory | Original 2001 | Current HD candidate |
|---|---:|---:|
| Extracted files | 859 | 918 |
| Total extracted bytes | 171,999,740 | 247,952,164 |
| .map files | 63 | 179 |
| Main gm/ GM1 atlases | 180 | 180 |
| .tgx files | 503 | 534 |

Case-insensitive path comparison across the complete trees: 748 common paths; 741 byte-identical; 7 changed; 111 original-only; 170 current-HD-only.

The 7 changed common files are gfx/edge_military_1280r.tgx, gfx/startup screen.tgx, gm/interface_buttons.gm1, sh.tex, stronghold.cfg, Stronghold.exe, and stronghold.mlb. The Windows executable is not an Xbox build input. The main GM1 collection remains 179/180 byte-identical; this HD archive is not a higher-resolution replacement set for the main building, unit and terrain atlases.

## 3. MAP corpus comparison

| MAP comparison | Count |
|---|---:|
| Original MAP files | 63 |
| Current HD MAP files | 179 |
| Common paths | 54 |
| Common, byte-identical maps | 54 |
| Common, changed maps | 0 |
| Original-only maps | 9 |
| Current-HD-only maps | 125 |

All 29 files named mission*.map are present in both trees and are byte-identical. Their filenames alone do not prove the campaign-to-map mapping, mission scripting, or complete campaign coverage.

## 4. Structural preflight results

A repeatable host-only preflight utility is added at tools/research/audit_map_corpus_structure.py; its synthetic regression tests are in tools/tests/test_map_corpus_structure.py.

| Corpus | Files checked | Structural pass | Structural fail |
|---|---:|---:|---:|
| Original 2001 | 63 | 63 | 0 |
| Current HD candidate | 179 | 179 | 0 |
| Total | 242 | 242 | 0 |

The preflight checks MAP magic, preview/description framing, U1-U4 block boundaries, accepted directory layouts, section counts, unique section IDs, compression flags, stored/uncompressed sizes, data-region bounds, and pairwise section-range overlap.

The current HD maps use the 2,036-byte / 100-slot directory layout. Section counts range from 78 to 89 (88 sections: 95 maps; 89: 68; 87: 5; 86: 5; 85: 4; 79: 1; 78: 1). All 179 maps contain the following sections with the same declared size/compression pair:

| Section ID | Declared uncompressed bytes | Compression flag | Present |
|---:|---:|---:|---:|
| 1001 | 160,800 | 1 | 179/179 |
| 1005 | 80,400 | 1 | 179/179 |
| 1036 | 160,800 | 1 | 179/179 |
| 1037 | 80,400 | 1 | 179/179 |
| 1045 | 80,400 | 1 | 179/179 |

Reproduce the structural audit after extraction:

    python3 tools/research/audit_map_corpus_structure.py /path/to/extracted/maps --summary-only --json-out map-structural-report.json
    python3 tools/tests/test_map_corpus_structure.py

## 5. MAP size and building-type layer coverage

A second read-only pass over the extracted original and current HD candidate inventories confirms that both corpora contain section 1049 (80,400 uncompressed bytes, compressed) and section 1050 (four raw bytes) in every map:

| Corpus | Section 1049 | Section 1050 |
|---|---:|---:|
| Original 2001 | 63/63 | 63/63 |
| Current HD candidate | 179/179 | 179/179 |

The raw section-1050 values were read directly from the validated directory data region and decoded as little-endian 32-bit integers. No decompression is involved for this uncompressed section.

| Map size | Original 2001 | Current HD candidate |
|---:|---:|---:|
| 160 | 5 | 7 |
| 200 | 17 | 39 |
| 300 | 25 | 63 |
| 400 | 16 | 70 |

The pinned runtime MAP parser already exposes `stronghold_map_directory_get_map_size()`, which validates section 1050 and accepts only 160, 200, 300 or 400. The corpus C probe is extended to record that validated map size for every file, and to decode section 1049 with its exact declared 80,400-byte one-byte layout and CRC before emitting a 256-value histogram.

The Sourcehold community map-section overview labels 1049 as a tile map of building-type identifiers and 1050 as map size. Its overview notes that much of its data reflects Crusader and that cross-edition differences can exist. We therefore retain 1049 as a **candidate building-type layer**, not as proof of collision, occupancy, ownership, or buildability semantics. It is diagnostic evidence for later cross-checking against Stronghold 2001 map/editor observations, not yet a production `StrongholdRtsCellQuery`.

## 6. Explicit limits — what this does not prove

This pass reads MAP headers and directory metadata. It does not decompress section payloads, verify their CRCs, interpret their fields as terrain/water/height/occupancy/ownership, validate GM1 resource references, or show that any map can be played in the Xbox runtime. It is not a substitute for the existing C map_corpus_probe payload/CRC checks or source-based section-semantic work.

The map inventory is not mission acceptance. The current main.c still feeds RTS controls in XAM shadow mode; it does not dispatch those actions into the RTS simulation. Production MAP-to-cell-facts, verified building blueprints, live unit roster/order consumers, the complete mission loop, save/load and physical-console acceptance remain open.

## 7. Next gates

1. Run the existing C map_corpus_probe against the original and current-HD MAP corpus, retaining per-map decompression and CRC results.
2. Correlate verified section IDs with the pinned Stronghold 2001 reference and actual game behavior; do not infer section semantics from sizes or names.
3. Confirm the mission filename/mission database mapping and campaign sequence before claiming mission coverage.
4. Keep the current 132,672,590-byte HD archive un-pinned until its provenance and promotion into the private asset source are explicitly accepted.
5. Only after verified MAP semantics exist, bind the production cell-query callback and simulation consumers into the live native mission loop.

No proprietary game payloads are included in this report or the new source/test files.
