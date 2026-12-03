# REV.33 — FULL ARSENAL implementation record

## Normative rule R23
For each task, exhaust applicable channels C1–C4: primary-source inspection at pinned revisions; executable calculations; machine-readable image statistics before visual review; and parser fuzz/property tests. Do not equate an unavailable external input with a closed task. Record failed attempts and residual dependencies explicitly.

## Primary-source facts verified for this patch
- Sourcehold MAP Construct schema: preview is a length-prefixed block with uncompressed size, compressed size, CRC32 and compressed data; description follows it. Sourcehold source: `sourcehold-maps/structure/construct/construct_map_brief.py`.
- Sourcehold Preview decoder: decoded preview consists of a 512-byte palette and indexed image bytes; `get_image()` constructs a square image and current code assumes 200×200. Source: `sourcehold-maps/sourcehold/maps/Preview.py`.
- Sourcehold map README documents preview extraction via `map_preview_image.py extract`.
- GM1 reference README documents the Core and Tests projects and .NET 8 build/test commands. The pinned reference revision is `8402c8ddd232739052ef1de059a031a7b59fdc90`.

## B10–B12 implementation
- B10 adds `tools/research/scan_map_previews.py`: independent Sourcehold parse, decoded preview length and CRC checks, 200×200 validation, per-map SHA-256, unique RGB count, RGB entropy, and horizontal/vertical gradient sums. `inspect-cab.yml` runs it on all 63 MAPs and fails if the corpus count differs.
- B11 adds a pinned Sourcehold GM1 Core solution build/test in the same research workflow.
- B12 adds full 256-bin per-map histograms for sections 1037 and 1045. Section 1005 remains included in the 63-map native scan with its existing value distribution. No visual threshold is selected before corpus output exists.

## Boundaries
- These jobs are research/verification, not gate closure. No MAP→GM1 lookup table or MAP-driven world renderer is authorized by this patch.
- Sourcehold documents often describe Crusader semantics; every result remains a hypothesis until validated on original Stronghold 1 evidence.
- The GM1 reference test run is not yet a shared-corpus differential test.
- Fuzz/property testing remains required for any new production parser code; this patch adds a research script only and does not alter binary parser behavior.
