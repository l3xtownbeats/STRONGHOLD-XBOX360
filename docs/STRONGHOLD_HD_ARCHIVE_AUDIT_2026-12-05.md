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
- 1,271 runtime data files: 513 TGX under `data/gfx`, 29 `data/gfx8` entries, 180 GM1 under `data/gm`, 179 MAP under `data/maps`, 368 help assets under `data/help`, and the two selected Russian text resources.
- Total runtime data bytes: 252,889,580.
- ZIP package: 174,990,876 bytes; SHA-256 `d168c1e538f135a7ee465c987cff967acc05e8ce9546499d4a687354e5acc48e`.
- ZIP integrity test: **PASS** (no corrupt entries).

This is a **diagnostic asset/runtime package**, not a finished Stronghold port.

## 5. Missing source domains and release boundary

The current HD archive contains no `.wav` or `.bik` members, and no `fx/` or `binks/` directory. The presence of `binkw32.dll` does not supply video content. Audio, music, sound effects, FMVs and their playback paths therefore remain unimplemented/unverified.

The current native XEX remains an asset/render/text diagnostic scaffold. Full economy, worker simulation, building construction/production, combat/siege, AI, campaign progression, final RTS controller flow, save/load, and physical Freeboot/RGH/JTAG acceptance remain open.

CI run `47425604638` on commit `277ab38ceab792dbb0b6ca528db8f1d2d6508d77` completed successfully: host tests, static analysis, pinned XSDK XEX2 build, Xenia canary, release-lock validator, and diagnostic pre-N publication passed. Real private-asset GATE-B and G3 were **SKIPPED**. The v1.0 publisher was **SKIPPED**. No physical-console PASS is claimed.

The repository's private source lock must remain `awaiting_private_source`: local Library extraction does not create an immutable private repository/commit mounted into CI, and this report does not close R93 or any real-asset gate.


## 6. Original Stronghold 2001 vs current HD archive — byte-level comparison

The separate user-provided `Stronghold 2001.rar` was also re-read and extracted independently:

| Archive | Stored bytes | SHA-256 | Files | Extracted bytes | Read failures |
|---|---:|---|---:|---:|---:|
| Original `Stronghold 2001.rar` | 91,185,404 | `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95` | 859 | 171,999,740 | 0 |
| Current `Stronghold HD.rar` | 132,672,590 | `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82` | 918 | 247,952,164 | 0 |

### Gameplay maps

- Original archive: **63 MAP files / 63 unique contents**.
- Current HD archive: **179 MAP files / 104 unique contents**.
- **All 63 / 63 original MAP payload hashes are present in the HD archive.**
- 54 original maps are byte-identical at the same relative path.
- The remaining 9 original filenames were renamed in HD; their payloads are still byte-identical.
- HD contains **41 additional unique map contents** beyond the original 63. The 179 file entries also contain 75 duplicate copies (typically paired language/filename variants).

This establishes complete byte-content coverage of the original 63-map corpus by the current HD archive. It does **not** decode or certify MAP gameplay semantics, tile-to-GM1 relationships, mission triggers, or campaign progression. G2 remains open.

### GM1 and TGX

| Resource family | Original | HD | Same-path identical | Same-path changed | Original-only | HD-only |
|---|---:|---:|---:|---:|---:|---:|
| GM1 | 199 | 180 | 179 | 1 | 19 | 0 |
| TGX | 503 | 534 | 500 | 2 | 1 | 32 |
| ACT | 7 | 7 | 7 | 0 | 0 | 0 |
| BMP | 1 | 1 | 1 | 0 | 0 | 0 |

GM1 exception requiring a separate visual/entry audit before replacement:

- `gm/interface_buttons.gm1`: original 833,808 bytes, SHA-256 `64b9747b5c1cab35868b4f65b9ad07db772da8c9352c7fbc3435ece56936ced6`; HD 865,320 bytes, SHA-256 `98fb83fa515868ff8db0edec5eda1eb56196dd67e914f64cda03a25e8619e8de`.

The 19 original-only GM1 files are under `Super Castle Attack/`, not the HD Stronghold runtime tree. The terrain reference `gm/tile_land8.gm1` is byte-identical in both editions (366,384 bytes; SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`).

TGX exceptions requiring a decoded visual diff before selecting the HD copy:

- `gfx/edge_military_1280r.tgx`: original 59,820 bytes, SHA-256 `927de6455e00c4bb32c9f06014ef8236f51ca430423223c4f25027d7497778cc`; HD 60,032 bytes, SHA-256 `25da1bfab76ff7d9c960eeb907945b616cf808f0e4416a416e44417d4c94a100`.
- `gfx/startup screen.tgx`: original 357,440 bytes, SHA-256 `1744478724b0759a00dfc62836023ff5123af632ce522bd828e2c44a323fd6fc`; HD 421,804 bytes, SHA-256 `d7b8bc26d5ddc8403ac43b65b88f29e34e31e5860f36ec9bc6602171821a29e3`.
- Original-only TGX: `gfx/logo2.tgx` (95,124 bytes; SHA-256 `905ced7f133348b61fd0f434e34de1eccbd7a6ef51a555fbb8079374a43a6add`).
- HD-only TGX entries: 32, including additional resolution-specific edge and startup artwork.

### Edition-specific runtime files

The two editions are not byte-compatible replacements for all root files:

| Resource | Original | HD | Treatment |
|---|---|---|---|
| `sh.tex` | 205,026 bytes; `6332f7814ebacc8b3049f98859d3de5d5d9f8e0ef52a1c2700f8daabf5914110` | 201,000 bytes; `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e` | HD is the selected runtime source |
| `stronghold.mlb` | 56,454 bytes; `3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114` | 86,206 bytes; `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401` | HD layout is runtime; Russian candidate is a separate 81,526-byte overlay |
| `stronghold.cfg` | 451 bytes; `b9fae5d525f9878a8b134f3e1d63fc9781e4a9cc0d84303a2b606c9f3ac94e72` | 451 bytes; `7a84f5548097da9873b1baf4a91912ae8d87112025702018c365dba2dc3f1e84` | Do not replace without field-level diff |
| `Stronghold.exe` | 2,352,416 bytes; `03ab4f6078420f0e659e3ba30b030fe5cdd000ec1469ff11f104e05711bd79bd` | 2,787,616 bytes; `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` | Windows reference only; never shipped as the Xbox runtime |

The original archive's 53 WAV files are all under `Super Castle Attack/fx/`; they are not accepted as the main Stronghold game's complete audio set. The current HD archive has no WAV or BIK content. No complete SH1 audio/FMVs source is established by these two archives.

### Engineering conclusion

The current HD source is a valid HD runtime asset base with all original campaign MAP payloads preserved byte-for-byte and 41 additional unique maps. Use per-resource provenance: do not replace the changed GM1/TGX/config resources blindly. The MAP/G2 semantic and GM1 visual gates still require their own evidence and are not closed by hash identity alone.


## 7. Help assets staged and runtime-directory completeness

The separate user-provided `Streaming Assets.rar` was re-read in full:

- 8,254,261 stored bytes; SHA-256 `35cb2f7ff0d1984177303b7383a8b914e2688d92b92c16a6ea451c68952c98e4`.
- 368 files / 9,106,084 extracted bytes; 0 read/decompression/size failures.
- 270 HTML pages (135 English + 135 Russian), 96 PNG images, 1 CSS and 1 TTF.
- Staged under `data/help` in the private deployment package. A complete native help viewer is not integrated yet; this is source/data staging only.

The current `asset_probe.c` requires six directories: `gm`, `gfx`, `gfx8`, `fx`, `maps`, `help`. The deployment contains **5/6**; `fx` remains missing because the supplied HD archive contains no main-game SFX. No empty directory was added to fake the readiness check. The XEX must continue to report incomplete data, not READY.
