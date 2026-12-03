# Stronghold (2001) → Xbox 360 Freeboot — REV.76 APEX
## Engineering checkpoint — 2026-12-04

This file records the public-repository engineering state. It does not contain or replace original game assets.

## Current verified baseline

- Repository: `l3xtownbeats/STRONGHOLD-XBOX360`
- Branch: `main`
- Last previously verified successful CI: run #259, commit `5ec46c5dec746de4e728b230fe9511b1c0cd8aa1`.
- Run #259 passed host smoke/tests, static analysis, R101 source-level NAND/flash safety gate, XSDK toolchain/library checks, SDL-xenon build, and XEX2 compilation.
- Private-resource validation gates GATE-B and G3 were skipped; they are not passed.
- The published XEX remains a diagnostic renderer/asset probe, not a complete playable Stronghold port.

## New GM1 atlas correction committed

Two commits were pushed to `main`:

1. `7ca727ff9d7f9af30f6650ce7153f555f7a3095a` — `fix(gm1): include horizontal offset in atlas bounds`
   - In `xbox360/gm1_decode.c`, collection bounding-box calculation now uses `offset_x + horizontal_offset`, matching the destination placement calculation.
   - Previously, placement used the horizontal offset but the collection bounds did not, which could clip/shift a multi-part atlas when a part had a non-zero horizontal offset.

2. `900c9028bc5b401d7406dfca36ecc24e4335d67a` — `test(gm1): cover horizontal offset atlas bounds`
   - In `xbox360/tests/test_gm1_collections.c`, added a synthetic two-part fixture with a non-zero horizontal offset.
   - The regression test checks the resulting collection width, transparent gap, pixel positions, and RGBA values.

CI runs triggered by the two pushes:
- Run #260, head `7ca727ff9d7f9af30f6650ce7153f555f7a3095a`: queued at checkpoint time.
- Run #261, head `900c9028bc5b401d7406dfca36ecc24e4335d67a`: queued at checkpoint time.
- Do not report these runs as passing until GitHub Actions reports completed/success.

## Winter Mod 1.1 integration materials

Previously prepared integration kit:
- `Stronghold360_WinterMod11_Integration_Kit.zip`
- Size: 5,271,690 bytes
- SHA-256: `6c5fc81e4b0757d06d8c5de3f164c04fe9e07d174b6cc2ac4383d18f08a04791`
- Atlas candidate: `data/bake/tile_land8-atlas.shbe` (1,179,672 bytes), intended for `Hdd1:\\Games\\Stronghold360\\data\\bake\\`.
- Optional `frontend-main.shbe` and `startup-screen.shbe` are options only; do not install automatically.
- GM1 candidate catalog includes 17 previews. Matching data type and entry count alone do not prove binary/header compatibility; do not overwrite base GM1 resources until validated.

## Technical boundaries and remaining work

- Current XEX is a diagnostic asset probe with Xenos display/controller input and SHBE/TGX/GM1 plus first-MAP-section preview paths. It is not full gameplay.
- GM1 tile-atlas decoder accepts 512 TYPE_TILE records for the audited `tile_land8.gm1`, but independent pixel-equivalence is not yet proven.
- MAP structure audit: 400 rows; 80,400 tiles; 401×401 lattice; diagonal adjacency counts are audit observations, not proof of complete terrain semantics.
- Unresolved: full GM1 overlay composition, MAP-to-GM1 semantic mapping, meaning of MAP flag `1037`, gameplay systems, buildings/objects, and physical Xbox 360 launch/visual acceptance.
- GATE-B and G3 require private original MAP/GM1 resources and must remain blocked until those resources are supplied and validated.
- Keep original assets private and SHA-256 manifested. Public repo should contain decoders, format notes, synthetic fixtures, and tests only.

## Safety and build policy

- Do not access or modify NAND/flash.
- Do not bypass Source Lock R93 or private-resource validation.
- Do not claim a full port or release-ready v1.0 from diagnostic XEX/host tests.
- Preserve minimal diffs, deterministic tests, explicit hashes, and reproducible build evidence.
