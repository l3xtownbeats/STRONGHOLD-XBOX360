# R2.28 — Ten verified HD MAP tile streams retained in native world data (2026-12-06)

## Input and audit scope

Input archive SHA-256: 6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82.
Pinned executable SHA-256: 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0.
All 179 files in the extracted HD maps folder were structurally inspected. Result: 179/179 accepted, zero metadata/range/overlap errors. Version counts: tag 152 (2 maps), 154 (79), 155 (30), 158 (68). Every map uses the legacy 100-entry / 2036-byte directory.

All 179 maps contain these ten records and identical expected uncompressed lengths:

| ID | Bytes | Values | Width | Storage |
|---|---:|---:|---:|---|
| 1001 | 160,800 | 80,400 | 2 | DCL |
| 1002 | 160,800 | 80,400 | 2 | DCL |
| 1003 | 321,600 | 80,400 | 4 | DCL |
| 1004 | 160,800 | 80,400 | 2 | DCL |
| 1005 | 80,400 | 80,400 | 1 | DCL |
| 1006 | 80,400 | 80,400 | 1 | DCL |
| 1008 | 160,800 | 80,400 | 2 | raw |
| 1036 | 160,800 | 80,400 | 2 | DCL |
| 1037 | 80,400 | 80,400 | 1 | DCL |
| 1045 | 80,400 | 80,400 | 1 | DCL |

Element widths match the public Sourcehold MAP section class declarations. The offline pass checks directory tables, IDs, section extents, flags, overlaps and inner DCL length headers. It does not claim every payload in all 179 maps was inflated and CRC-checked by that separate audit.

## Runtime changes

Expanded StrongholdMapWorld from three to all ten tile streams. Each load preflights every required ID and exact length, decodes DCL through the existing CRC-checked section decoder (or copies raw section 1008), and only then publishes the world object. The caller-owned backing buffer is 1,447,200 bytes for 80,400 serialized tile positions.

The tile lookup API returns each section under its numeric ID and source element width. Main runtime telemetry reports all ten values for its sampled tile, and candidate inspection includes sections 1036 and 1037.

## Semantic boundary

Only section 1002's GM1 record-reference usage has independent game-specific correlation. The other values remain numeric/raw; this change does not rename them as elevation, terrain class, water, passability, occupancy or resources. Those meanings still require HD-only structure recovery and correlation.

## Tests

test_map_world.c builds a synthetic ten-section map with all 80,400 entries, checks every width and a representative value per section, verifies coordinate/index lookup, and rejects a missing layer, wrong length or insufficient storage. Existing asset-stage and Fast Track compile/run this regression.

## Acceptance boundary

This broadens actual MAP ingestion and native world-state access. It is not yet a complete Stronghold world simulation or world renderer; original building/unit logic, terrain semantics, AI and production controller-host actions remain incomplete.
