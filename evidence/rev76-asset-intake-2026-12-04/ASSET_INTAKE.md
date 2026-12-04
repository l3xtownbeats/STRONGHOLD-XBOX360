# Stronghold REV.76 — MAP + GM1 HD asset intake

**Date:** 2026-12-04  
**Source:** user-provided `Stronghold - MAP + GM1 HD.rar`  
**Scope:** private asset intake, structural inspection, and reference-compatible RLE audit. This is not a playable-build or console-runtime certification.

## Source and extraction

- Archive size: `116,917,734` bytes
- Archive SHA-256: `c9841a39bbaf3f214d8a0cb1aa157b9a6f48247c29b3d47a6904c2e869d9a047`
- Archive records: `842`; extracted files: `837`
- Extracted payload: `213,385,784` bytes
- Extraction/read/size errors: `0`

The private asset source was normalized to the port's expected layout: `data/maps/`, `data/gm/`, `data/gfx/`, and `data/gfx8/`. English and Russian manuals were retained under `reference/`.

## Inventory and checks

| Resource | Files | Result |
|---|---:|---|
| MAP | 115 | All share the inspected header signature (`0xffffffff`, `0x9e40`, size-pair relation). Full section decoding and semantic mapping remain separate work. |
| GM1 | 180 | All 180 table layouts and entry ranges passed structural bounds checks. |
| TGX | 532 | 532/532 pass a Python audit mirroring the pinned MIT reference RLE token semantics. |
| ACT | 7 | Preserved as palette/campaign-map support resources. |
| BMP | 1 | Preserved as campaign-map support image. |
| PDF manuals | 2 | Preserved as English and Russian references. |

### GM1 type distribution

| GM1 type | Files | Entries | Reference-compatible RLE entries |
|---:|---:|---:|---:|
| 1 | 18 | 1,883 | 1,883 |
| 2 | 104 | 35,182 | 35,182 |
| 3 (`TYPE_TILE`) | 20 | 13,264 | 13,264 |
| 4 | 3 | 1,316 | 1,316 |
| 5 | 4 | 697 | Not decoded; format still unresolved |
| 6 | 31 | 1,644 | 1,644 |
| **Total** | **180** | **53,986** | **53,289** |

All 20 `TYPE_TILE` files passed per-entry payload range checks and sequential collection grouping, comprising `5,665` groups. The 697 type-5 records are intentionally not described as corrupt; they require a dedicated format decoder instead of the current raw-RGB555 assumption.

The reference-compatible audit follows the pinned `PodeCaradox/Gm1KonverterCrossPlatform` Core TGX rules at commit `8402c8ddd232739052ef1de059a031a7b59fdc90` (MIT). It is a Python semantic mirror of the published decoder, not a claimed execution of the .NET exporter or a pixel-differential for every file. The standalone `gm/tile_land8.gm1` is a stronger match: its SHA-256 is `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`, exactly the input hash documented in the project's successful G3 run `47121778578`.

## Port integration findings

The current Xbox C TGX decoder is stricter than the pinned reference: it rejects unknown/legacy token codes and trailing scanline-alignment bytes. The archive contains `8,778` occurrences of those token cases. This explains why the strict local C subset accepts fewer standalone TGX files than the reference-compatible audit. It is a decoder-compatibility issue to fix with host regression tests; the archive files should not be rewritten to accommodate it.

The 115 MAP files are staged under `data/maps/`, but the intake only checks the common header/signature and size relationship. It does not claim that the MAP sections have been fully decoded, that all 1036/1037 semantics are known, or that terrain-to-GM1 lookup is solved.

## Private source manifest

- Private source root: `stronghold_private_asset_source/`
- Manifest: `SHA256SUMS.txt` (`837` entries)
- Manifest SHA-256: `a24db92eb0057e0a544305c484087b3ff07c68022c6da40f0a2754bd0f1bcb80`
- Private package ZIP SHA-256: `06caab59997e5a06a8ca05428a2377413908b307bbc4beb1d906ce38b7a015b7`

The source root matches the bake tool's `--source-root` / `--manifest` layout. Keep the original resources, private manifest, and ZIP out of the public repository/release archive. Only this hash/summary report is suitable for the public project evidence log. Confirm ownership/licensing before any redistribution.

## Status

**Intake complete; not yet integrated into a distributable build.** No public XEX was modified, no MAP semantics were guessed, and no physical Xbox 360 test is claimed. Next implementation gate: update the C RLE decoder to match the pinned reference behavior, add regression fixtures for all token classes and valid alignment tails, then run the existing GM1/TGX bake and full project CI.
