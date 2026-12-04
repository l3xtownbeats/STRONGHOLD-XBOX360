# Xenia Canary — original-source diagnostic baseline

**Run:** GitHub Actions `47428479502`  
**PR head at run:** `264f578c25653831783bd3a3fd1d4f0b1d8530d8`  
**Merge commit used by CI build/artifact names:** `d67948bb7abf5362553e4f06fe002b419839dd1c`  
**Xenia revision:** `60622f4`  
**Result:** Xenia diagnostic profile PASS; physical-console acceptance remains NOT TESTED.

## Executed XEX and measured result

The Canary ran the separate `StrongholdXeniaProfile.xex`, not the retail-path `default.xex` directly. Profile XEX:
- Size: 552,960 bytes.
- SHA-256: `b3c007b1374c02caacfe0637b4392aa13042027865743f19c1fa3094d2943ccb`.

Profile JSON:
- Scope: `original_map_preview`.
- Renderer: shared TGX textured quad, offscreen Xenos path.
- Internal render target: 1280×720.
- Windows: 39 one-second windows.
- Minimum measured window rate: 59.941 FPS.
- Maximum frame time: 17,428 μs.
- Frames over 50 ms: 0.
- Memory samples: 3; title heap remained 1 MiB, title physical allocation 16 MiB, Xenos texture residency 256 KiB; reported growth: 0 bytes.
- Map: original `mission0.map`, 200×200; CRC expected/actual `B7109A02`; 40,000 tiles in the rendered preview mesh.

This is a useful timing/renderer smoke test. It is not the full performance acceptance matrix: it does not exercise gameplay, battles, unit simulation, map transitions, save/load, P95/P99 frame-time percentiles, or physical Xenon hardware. The offscreen profile is paced at 60 Hz; it cannot be described as proof of 60 FPS gameplay on an Xbox 360.

## Exact source-data limitation

The Xenia staging manifest in this run records these actual mounted test files:

| Resource | Mounted test SHA-256 | Selected HD-RU runtime SHA-256 |
|---|---|---|
| `data/sh.tex` | `5b9440d66d454d23ea203b6d5869e374f05368c71c3bd7fce83c7f3ac0c854cf` | HD source `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`; localized output `f5aead3ae23b6e167af0ddfa1a22abeaa5d5ba57162ae6487701121084ab02ae` |
| `data/stronghold.mlb` | `3079807c027600e8055fefe894934584c61e1ed8f5cdd6ca52a23d8482e52114` | selected HD-RU candidate `704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55` |

Therefore this Xenia pass validates loading/parsing of the original staging tables and the MAP preview only. It **does not** validate the selected 201,022-byte HD-RU `sh.tex` output or the 81,526-byte HD-RU `stronghold.mlb` candidate. The mounted MLB is the original Russian donor/reference file, not the selected 384-record HD-layout runtime candidate.

The CI workflow intentionally stages legally owned source archives and does not publish the private HD-RU resource bytes. A separate private-data Xenia/physical test must stage the two hash-pinned HD-RU resources without committing or redistributing their proprietary-derived contents.

## Build package identity

The corresponding FreeBoot/RGH/JTAG staging distribution in this run is a diagnostic/incomplete-port package, not v1.0:
- Distribution ZIP: 948,096 bytes; SHA-256 `1208265a31f1b2804c4a7a2050682d6797aa58aed4199f1fb9601015b7178673`.
- Inner `Stronghold360-XEX2-FreeBoot.zip`: 472,872 bytes; SHA-256 `bd4a2959cdaea0ad5a6272582523820b0b8ab225fb08f8a2c3e476a29d9c7fd3`.
- `StrongholdXbox360.xex` and `default.xex`: each 552,960 bytes; identical SHA-256 `a9af7a8b066c481f4873131c6c8c9d6f9d469f14d6d5d430b9f63d2af7916a16`.
- XEX2 retail/import metadata check: PASS, title ID `0x53545250`, two libraries, three sections.
- R101: PASS, 113 source files / 7 XEX files / 586 imports / zero NAND or flash imports.

The package explicitly states that the current native build is an incomplete port and that physical-console launch and complete gameplay are unverified. It is a CI staging artifact, not an official public release, not a GOD package, and not product acceptance.

## Next validation steps

1. Run the same XEX2 against the exact selected HD-RU `sh.tex` and 81,526-byte HD-RU `stronghold.mlb` in a private test workspace; record both hashes in the run report.
2. Verify semantic menu labels and mission briefing/hint lookups using the mounted HD resources, not a synthetic fixture or the original source archives.
3. Continue implementation of the interactive front end, real MAP/gameplay layer interpretation, objective evaluation and simulation.
4. Repeat the final performance and stability matrix on an actual Xbox 360 Freeboot/RGH/JTAG console.

No step above is closed by the baseline Xenia PASS.
