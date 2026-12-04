# Stronghold HD source inventory — 2026-12-05

This is a source and metadata audit for the native Xbox 360 port. It does not claim that the complete game is implemented or accepted on physical hardware.

## Verified source archives

| Source | Bytes | SHA-256 | Entries / regular files | Expanded bytes |
|---|---:|---|---:|---:|
| Stronghold HD | 132,672,590 | `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82` | 924 / 918 | 247,952,164 |
| Stronghold 2001 | 91,185,404 | `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95` | 867 / 859 | 171,999,740 |
| Stronghold DE | 166,014,178 | `1cf900a24d4e9ad3f7dbe2551ba8e378bde58db593e8632c125d26dc5c38e5a3` | 807 / 794 | 223,897,650 |

All three RAR5 archives were fully streamed through the decompressor; no member read or decompression errors were reported. Originals were not modified. The public repository stores no extracted proprietary payloads.

## Selected Stronghold HD runtime data

| Resource | Bytes | SHA-256 |
|---|---:|---|
| HD `sh.tex` | 201,000 | `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e` |
| HD `stronghold.mlb` base | 86,206 | `a0985fea52cdf45143d6fe0654ce13dc4139772e3aaf0728f94ad82d462b5401` |
| HD `gm/tile_land8.gm1` | 366,384 | `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7` |

The selected HD `sh.tex` contains 249 sections and 2,874 physical strings. The actual Russian text is CP1251 bytes widened into 16-bit little-endian words; it is not native UTF-16 Unicode Cyrillic. An independent parser found 2,759 strings with decoded Cyrillic across 204 sections. The native C reader now detects this encoding, supports native UTF-16LE too, and handles the HD table's single-NUL section tails.

The original-edition `sh.tex` is a comparison/reference file only; it must not replace the HD runtime table. The latest Russian HD MLB overlay candidate is documented in [NATIVE_RUSSIAN_TEXT_RUNTIME.md](NATIVE_RUSSIAN_TEXT_RUNTIME.md); its private bytes still require source-locked CI verification before integration is finalized.

## HD versus original 2001 assets

The two main install roots contain 748 shared relative paths: 741 are byte-identical and 7 differ. There are 170 HD-only and 111 original-only paths. Only one changed shared GM1 is present: `gm/interface_buttons.gm1`. The other changed paths are two TGX files, `sh.tex`, `stronghold.cfg`, `stronghold.mlb` and `Stronghold.exe`.

**Engineering conclusion:** the HD install is the correct base for HD data and resolution-specific resources, but the archive is not a full high-resolution redraw of in-game units, buildings and terrain. Most GM1 assets are byte-identical to the original. The identical HD `tile_land8.gm1` hash confirms this.

## Gameplay asset header inventory

A metadata-only pass covered all 714 HD sprite resources:

- 180 GM1 files: 104 type-2 animation, 31 type-6 constant-size, 20 type-3 tile atlases, 18 type-1 interface, 4 type-5 RGB555 and 3 type-4 font files.
- 534 TGX files: most common dimensions are 128×128 (218), 161×109 (49), 1024×768 (39), 800×600 (32), 123×109 (28), 74×155 (26), 46×80 (18), 426×342 (13) and 350×350 (13).
- All 714 files passed header, entry-range or dimension sanity checks.

This is not a claim that all pixel streams have been decoded, rendered or semantically mapped. The CSV inventory produced with the audit records paths, sizes, hashes and available header metadata for all 714 files.

## MAP corpus

- HD: 179 MAP files.
- Original 2001 main install: 63 MAP files.
- All 63 original MAP files exist byte-for-byte in HD after normalizing nine filename aliases.
- DE: 173 MAP files; of 104 same-name matches with HD, 95 are byte-identical and 9 differ. Keep the nine differing DE variants quarantined until section/payload CRC and gameplay checks pass.

A separate structural preflight validated the outer header and section-directory bounds for 179/179 HD, 63/63 original and 173/173 DE MAP files. It checked magic, offsets, section IDs, non-overlap, compression headers and declared sizes. It did **not** decompress section payloads or verify their embedded CRCs.

## Stronghold DE boundary

The DE archive has 212 PNG files, 173 MAP files, 405 HTML, 2 CSS and 2 TTF files. It has no GM1 or TGX gameplay atlases in this archive. Its PNGs are principally help illustrations, campaign/splash artwork and presentation screens—not drop-in in-world unit/building sprites.

## Native Xbox 360 acceptance boundary

Fast Track run [47425604638](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47425604638) passed host tests, static analysis, R101, pinned XSDK/XEX2 build, packaging and a separate Xenia telemetry harness. The CI's private real MAP/GM1 spot-checks were skipped. The Xenia result is diagnostic telemetry-only, not a playable Stronghold test.

The diagnostic XEX pair from that run:
- `StrongholdXbox360.xex` / `default.xex`: 544,768 bytes each, SHA-256 `cb49f97b01a476ce9978876af3121f70e759ba000c7fd37660a94746786fbe7d`.

Xenia ran the separate telemetry title for 41 windows: min 59.942 FPS, max frame 17,887 µs, zero frames over 50 ms, 1 MiB heap peak, zero physical-memory growth and 65,536-byte Xenos texture peak. This is not a gameplay FPS result.

No physical Xbox 360 Freeboot/RGH/JTAG acceptance, full campaigns, complete Russian menu/HUD/help, save/load, final GOD package or playable-game acceptance is claimed. The native XEX remains a diagnostic/game-engine bring-up scaffold.

## Next technical work

1. Source-lock and verify the latest Russian HD MLB overlay against the exact HD base.
2. Run the C MAP decoder with PKWARE DCL decompression and section CRC checks across all 179 HD MAPs.
3. Decode and visually inspect GM1/TGX payloads, then map type-3 tile collections and all sprite parts to runtime object IDs.
4. Bind HD `sh.tex` keys to every actual menu, HUD, building, unit, help and campaign text consumer.
5. Implement remaining simulation, campaigns, input, save/load, audio and video systems; profile real 1080p internal rendering separately from scaler output.
6. Validate the full game and all deliverables on a physical Xbox 360 before any full-release claim.

