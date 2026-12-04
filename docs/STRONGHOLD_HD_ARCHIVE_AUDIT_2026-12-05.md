# Stronghold HD source archive intake — 2026-12-05

**Scope:** the exact user-provided Library file `/Stronghold HD/Stronghold HD.rar`, full RAR5 read/extraction, runtime asset inventory, Russian text source verification, and a private RGH deployment package. No proprietary payload bytes are committed to this public repository.

## 1. Archive identity and extraction

| Field | Result |
|---|---|
| Input | `Stronghold HD.rar` |
| Stored bytes | 132,672,590 |
| SHA-256 | `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82` |
| Format | RAR5 |
| Files read | 918 |
| Directories | 6 |
| Extracted bytes | 247,952,164 |
| Full member streams read | 918 / 918 |
| Decompression/read/size failures | 0 |
| Result | **PASS** |

The extraction was performed into a disposable directory, separate from the source archive. Every regular member was read to completion, its extracted byte count was checked against the RAR header size, and a SHA-256 was calculated. The per-member manifest is retained in the private working package.

**Important source-version correction:** this exact 132,672,590-byte archive is not the same archive as an earlier file named `Stronghold HD.rar` (102,000,652 bytes, SHA-256 `0307d70549c3dd84aa90d0dc28cf0d7536d77daa69d65dda016b1313845aa54e`). Do not apply the earlier 837-file inventory to this newer source. The current archive was independently read and inventoried as 918 files.

## 2. Runtime asset inventory

| Runtime path | Count | Contents |
|---|---:|---|
| `gfx/` | 513 | TGX |
| `gfx8/` | 29 | 21 TGX, 7 ACT, 1 BMP |
| `gm/` | 180 | GM1 |
| `maps/` | 179 | MAP |
| Root text resources | 2 | `sh.tex`, `stronghold.mlb` |

Additional root files include the Windows `Stronghold.exe`, Bink/Miles DLLs, cursor files, configuration, an icon, a shortcut, and a help file. The Windows executable is a reverse-engineering/reference input only; it is not part of the Xbox runtime.

Two important data files match existing reference identities exactly:

- `gm/tile_land8.gm1`: 366,384 bytes; SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`.
- `maps/mission0.map`: 713,666 bytes; SHA-256 `ab7fe991204080f7c24dd6188fe8f59f08e7f208e458ef0c84902c65c62674d4`.

## 3. Russian runtime data verification

The actual `sh.tex` extracted from this archive is:

- 201,000 bytes; SHA-256 `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`.
- 249 sections, 2,874 physical records, 2,861 populated, 13 empty.
- 2,759 records contain Cyrillic after CP1251-widened decoding; 74,707 Cyrillic code units across 204 sections.
- Encoding profile: `CP1251_WIDENED`.
- Independent verifier result: **PASS**.

The original HD `stronghold.mlb` in the archive is 86,206 bytes, SHA-256 `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401`. For the private runtime deployment, it is replaced by the user's selected Russian HD-layout candidate:

- 81,526 bytes; SHA-256 `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55`.
- 384 physical records, 209 populated Cyrillic records, 175 empty records, 16 bytes of zero padding.
- Independent structural verifier result: **PASS**.

The source archive itself is not modified. The original HD MLB remains identified by its own source hash.

## 4. Native XEX and private deployment package

The private deployment package contains:

- `default.xex`: XEX2, 544,768 bytes; SHA-256 `cb49f97b01a476ce9978876af3121f70e759ba000c7fd37660a94746786fbe7d`.
- 903 runtime data files: 513 TGX under `data/gfx`, 29 `data/gfx8` entries, 180 GM1 under `data/gm`, 179 MAP under `data/maps`, and the two selected Russian text resources.
- Total runtime data bytes: 243,783,496.
- ZIP package: 166,603,427 bytes; SHA-256 `090a79064b6a856871513130e3aadd20096eb1634c50ec290b572562e5985c58`.
- ZIP integrity test: **PASS** (no corrupt entries).

This is a **diagnostic asset/runtime package**, not a finished Stronghold port.

## 5. Missing source domains and release boundary

The current HD archive contains no `.wav` or `.bik` members, and no `fx/` or `binks/` directory. The presence of `binkw32.dll` does not supply video content. Audio, music, sound effects, FMVs and their playback paths therefore remain unimplemented/unverified.

The current native XEX remains an asset/render/text diagnostic scaffold. Full economy, worker simulation, building construction/production, combat/siege, AI, campaign progression, final RTS controller flow, save/load, and physical Freeboot/RGH/JTAG acceptance remain open.

CI run `47425604638` on commit `277ab38ceab792dbb0b6ca528db8f1d2d6508d77` completed successfully: host tests, static analysis, pinned XSDK XEX2 build, Xenia canary, release-lock validator, and diagnostic pre-N publication passed. Real private-asset GATE-B and G3 were **SKIPPED**. The v1.0 publisher was **SKIPPED**. No physical-console PASS is claimed.

The repository's private source lock must remain `awaiting_private_source`: local Library extraction does not create an immutable private repository/commit mounted into CI, and this report does not close R93 or any real-asset gate.
