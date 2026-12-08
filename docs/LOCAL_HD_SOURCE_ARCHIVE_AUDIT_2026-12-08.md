# Local Stronghold HD source archive audit — 2026-12-08

## Scope and provenance

The local source archive `Stronghold HD.rar` was extracted for asset-recovery work. Archive SHA-256:

`6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`

Extraction result: 924 archive entries, 918 regular files, 247,952,164 extracted bytes. This is a local audit record; the proprietary payload is not committed to this public repository.

A second archive, `Stronghold 2001.rar`, was independently extracted (867 entries, 859 regular files, 171,999,740 bytes; archive SHA-256 `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95`). It is a separate source corpus and must not be silently mixed with HD assets.

## Confirmed Stronghold HD files

| Relative path | Bytes | SHA-256 |
|---|---:|---|
| `Stronghold.exe` | 2,787,616 | `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` |
| `sh.tex` | 201,000 | `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e` |
| `stronghold.mlb` | 86,206 | `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401` |
| `maps/mission1.map` | 685,750 | `a8bcd312d6ad8ae2f500a1bab1e0f23d3dd1ae81ebe6495112ac8e3c436d3738` |
| `gm/tile_land8.gm1` | 366,384 | `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7` |
| `gfx/SH1_Back.tgx` | 3,415,200 | `9edc33c0dd0086c904ede608dcf4cfc87dfe000a8526f5750427862b43ce071a` |

The HD extraction contains 513 files under `gfx/`, 29 under `gfx8/`, 180 under `gm/`, and 179 under `maps/`.

## Runtime integration implications

- The Mission 1 MAP file is present in the recovered corpus. The earlier Xenia log's `game:/data/maps/mission1.map unavailable` is therefore a staging/path/package integration failure, not proof that the source MAP is absent.
- The MAP-world loader already documents and validates sections 1003, 1005 and 1045. This archive provides a real Mission 1 input for the existing parser and runtime path.
- `tile_land8.gm1` is a real GM1 input for the existing GM1 adapter/bake pipeline; it is not evidence that every GM1 type is supported.
- The extracted `stronghold.mlb` and `sh.tex` are original HD source files. They are not certified Russian runtime replacements. Do not substitute an unverified MLB candidate.
- This archive extraction does not contain the expected `fx/` directory or BINK video assets. Do not manufacture empty placeholders or claim video/effects coverage.
- The source package `StrongholdHD_HDDATA_SourceStage.zip` is a byte-preserving staging aid, not an Xbox-ready game-data package and not a playable release.

## Next implementation gate

1. Stage the recovered tree into the exact runtime data root expected by the XEX, preserving relative paths and bytes.
2. Add a package-level manifest check that requires `data/maps/mission1.map`, `data/gm/tile_land8.gm1`, `data/sh.tex`, and `data/stronghold.mlb` with expected hashes.
3. Run the existing MAP-world loader against the real Mission 1 MAP in CI and record decoded section sizes/CRC outcomes.
4. Run GM1 adapter/bake tests on the real `tile_land8.gm1`; keep unsupported records fail-closed.
5. Re-run exact-XEX Xenia with the staged data mounted at the runtime's actual expected path. Only claim runtime asset success when logs show nonzero real asset records and the exact expected hashes.
6. Keep gameplay, Russian localization, controller-to-gameplay, physical FreeBoot launch, 1080p, 60 FPS and soak gates open until separately evidenced.

This audit intentionally records recovered inputs and a concrete next gate; it does not mark any release milestone closed.
