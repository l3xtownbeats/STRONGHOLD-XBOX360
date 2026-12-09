# CURRENT MAINLINE RECONCILIATION — 2026-12-09 (REV.14)

This section is the current observed status for `main`. Earlier REV entries remain historical and must not override this latest evidence snapshot.

## Current source and CI

- Current HEAD: `e11532ef80cb9ac019e62c24742681bf5fcd01b7`.
- Latest successful Fast Track: #5808 on `6b01b236937f6f3fcc929d408570de7407fb5799` — [SUCCESS](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346004263). Owner-authorized source archive lock, host smoke, host tests, static analysis, R101 and pinned-XSDK XEX2 build passed. Real-asset GATE-B/G3, Xenia Canary, release prep, release lock, upload and publishers were skipped.
- Mission 1 build #836 on the same baseline: [SUCCESS](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346005019).
- Current HEAD Fast Track #5809: [IN PROGRESS](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346425118).
- Current HEAD Mission 1 #837: [IN PROGRESS](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346425555).
- Full Closure #603: [IN PROGRESS](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48346004746).

No current-head success is claimed for #5809, #837 or #603 until the respective runs complete.

## REV.14 — latest original-PE32 CRT initializer finding

- The source PE C++ initializer table is independently locked at VA `0x0055231C`, first callable slot `0x00552320`, exclusive end `0x00552728`; 259 DWORD slots include one null sentinel and 258 unique callable roots.
- Exact table bytes SHA-256: `f3855469de7f8df92253aad86c6e5c21b215b4f2bac70921ec0ad3c4f06fb03c`.
- Full Closure run #598: [runtime trace](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48344488822). The first initializer target `0x00550E66` returned normally; next target `0x00550E88` stopped guest dispatch with exception `0xE0000003`.
- Commit `2ad5bd276a1b10521504cabeaab9d0ea3e3a4e9c` removes `0x00550E66` from the delay-load root set and keeps it in the separately verified CRT initializer table. Commit `6b01b236937f6f3fcc929d408570de7407fb5799` fixes the corresponding runtime-dispatch test boundary.
- This is not a completed initializer table, WinMain, game loop or gameplay frame. No physical console runtime is claimed.

## Release state

- No v1.0 or complete playable release is available.
- The newest published asset found remains the 6 December diagnostic pre-release [pre-4464](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases/tag/pre-4464-f8636dcf6126b0883c807a5f859d215f626f8dc2).
- ZIP: [StrongholdHD-DIAG-pre-N.zip](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases/download/pre-4464-f8636dcf6126b0883c807a5f859d215f626f8dc2/StrongholdHD-DIAG-pre-N.zip), 344,104 bytes, SHA-256 `e5c1b2cbb2d27935515f9d96e2fc484f9d16a66f81443db3d9901f7d692adcac`.
- No artifact/release was produced by Fast Track #5808 / Mission 1 #836; the public-binary guard skipped upload and both publishers. The public release is not a build of HEAD `e11532e`.

## Release lock

`gates.status` remains authoritative. G1/G3/G4/G5 are partial; G2, G5b, G6–G10, G11 and G12 remain pending. The release lock remains false. Do not mark the game playable from host tests or isolated XEX2 link evidence.

---

# CURRENT MAINLINE RECONCILIATION — 2026-12-09 (REV. UPDATE)

This section is the current observed status for the repository's `main` branch. Earlier REV entries below remain historical; do not use an older run or hash as the latest build.

## Latest source and CI

- Audited source commit: `35e71b9b267250f32c30c8132422c7e642dae696`.
- Fast Track #5788: **SUCCESS** — [workflow](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48340480403). Source-archive lock, smoke harness, host tests, static analysis, R101 and XSDK/XEX2 build passed. Real-asset GATE-B and G3 were skipped. XEX/log upload, PREP-RELEASE, release lock and publishers were skipped.
- Mission 1 build #816: **SUCCESS** — [workflow](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48340479886). XEX2 build and Aurora folder assembly passed; XEX/symbol upload was skipped.
- These two runs exposed no downloadable Actions artifacts. Their successful build/package steps do not constitute a published binary or full-game acceptance.

## Latest bridge change

Commit `35e71b9` adds host tests for map-overview routing and camera-recenter callback delivery, including unsupported/partial-result accounting. This is bridge-contract testing only; guest gameplay callback integration remains unproven.

## Release state

- No v1.0 or complete playable release is available.
- The latest published asset found is the diagnostic pre-release [pre-4464](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases/tag/pre-4464-f8636dcf6126b0883c807a5f859d215f626f8dc2), published 2026-12-06.
- ZIP: [StrongholdHD-DIAG-pre-N.zip](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/releases/download/pre-4464-f8636dcf6126b0883c807a5f859d215f626f8dc2/StrongholdHD-DIAG-pre-N.zip), 344,104 bytes, SHA-256 `e5c1b2cbb2d27935515f9d96e2fc484f9d16a66f81443db3d9901f7d692adcac`.
- That asset is based on an older diagnostic source revision, excludes original game data, and is not a playable full-game release. It is not the output of the 9 December CI runs.

## Acceptance boundary

Original PE32 execution, indirect-control-flow/SEH closure, real guest gameplay frame, complete game systems, sound/video, saves, full Russian UI and physical Freeboot/RGH/JTAG acceptance remain open. Do not promote `gates.status` or the fail-closed release lock from narrative documentation.

---

# Current status — 2026-12-09: original HD asset corpus verified

## Verified original source corpus

- Original 23-volume HD archive: identity, RAR CRC and extraction **PASS**; 2,913 files / 815,099,160 bytes extracted (about 777.3 MiB).
- 104/104 original MAP files passed the production MAP parser and current decoded-section CRC/schema checks.
- **180/180 GM1 files and 527/527 TGX files passed full decode** using production decoders; all 53,986 GM1 table entries passed validation, all non-tile GM1 image entries decoded, all 20 tile sets/collections decoded, and all 527 TGX images decoded.
- **Russian localization confirmed:** production `sh.tex` parser decoded 2,874 records in 249 sections; 2,759 records contain Cyrillic. Encoding is CP1251 widened into UTF-16 words. All records converted to UTF-8. Original `stronghold.mlb` has 384 records and no Cyrillic; it is not the Russian text source.
- Audio/video inventory: 1,933 WAV headers valid (PCM + IMA ADPCM), 95 BIK streams inspected, 41 RAW music files matched to the PE. Four other PE-referenced RAW names are absent from this archive; RAW format remains unproven.
- Separate 21-volume video corpus: 174 WebM files inspected (VP8, Vorbis/Opus audio); Xbox runtime playback/transcode path remains open.
- Detailed audit and metadata artifact IDs are recorded in `docs/HD_ORIGINAL_ASSET_CORPUS_AUDIT_2026-12-09.md`.

## Current release boundary

Original resources and the current MAP/GM1/TGX/MLB/TEX format decoders are corpus-verified. This is still not a playable port: original campaign execution, complete game-loop integration, DirectDraw/Xenos runtime parity, sound playback, SEH/indirect-call closure, complete Russian screen coverage, and physical Freeboot/RGH validation remain open. No full Aurora release is claimed.

---

# Current status — 2026-12-09: original HD asset corpus verified

## Verified original source corpus

- Original 23-volume HD archive: identity, RAR CRC and extraction **PASS**; 2,913 files / 815,099,160 bytes extracted (about 777.3 MiB).
- 104/104 original MAP files passed the production MAP parser and current decoded-section CRC/schema checks.
- **180/180 GM1 files and 527/527 TGX files passed full decode** using the production decoders. This includes 53,986 GM1 table entries, all non-tile GM1 image entries, all 20 tile-set/decoration collections, and all 527 standalone TGX images.
- Audio/video inventory: 1,933 WAV headers valid (PCM + IMA ADPCM), 95 BIK streams inspected, 41 RAW music files matched to the PE. Four additional PE-referenced RAW names are absent from this archive; RAW format remains unproven.
- Separate 21-volume video corpus: 174 WebM files inspected (VP8, Vorbis/Opus audio). This codec set is not yet validated for Xbox runtime.
- Detailed audit and metadata artifact IDs are recorded in `docs/HD_ORIGINAL_ASSET_CORPUS_AUDIT_2026-12-09.md`.

## Current release boundary

The original source corpus is verified and matches the approximately 800 MB target. The production GM1/TGX and MAP decoders pass the current corpus audits. This is still not a playable port: original campaign execution, complete game-loop integration, DirectDraw/Xenos runtime parity, sound playback, SEH/indirect-call closure, Russian coverage, and physical Freeboot/RGH validation remain open. No full Aurora release is claimed.

---

# Current status — 2026-12-09: original HD asset corpus measured

## Verified complete original source corpus

- Original 23-volume HD archive: identity check, RAR integrity and extraction **PASS**; 2,913 files / 815,099,160 extracted bytes (about 777.3 MiB).
- Corpus inventory: 180 GM1, 527 TGX, 104 MAP, 1,933 WAV, 41 RAW, 95 BIK plus the remaining original game files. This is consistent with the approximately 800 MB source-game size target.
- All 104 MAP files passed the current production MAP parser and audited section CRC/schema checks.
- All 1,933 WAV files passed RIFF/WAVE header validation. Formats include PCM 16-bit and IMA ADPCM 4-bit; full playback/event mapping is not yet validated.
- All 95 BIK files passed ffprobe stream inspection. A separate 21-volume video archive yielded 174 WebM files (VP8, Vorbis/Opus audio); those are not yet Xbox-runtime compatible.
- 41 archive RAW music files are referenced by the exact PE, but four other PE-referenced RAW names are absent from the archive. RAW encoding remains unproven.
- Detailed evidence: `docs/HD_ORIGINAL_ASSET_CORPUS_AUDIT_2026-12-09.md`.

## Current GM1/TGX decode audit

New workflow `hd-gm1-tgx-corpus-audit.yml` (run `48147228161`, commit `a67772cf5f32fa4f1cf9250b668d7ef2ceb7a80e`) is compiling the production decoders and attempting per-entry decoding of all 180 GM1 and 527 TGX assets. The run is not yet complete; do not treat it as a pass until its report is available.

## Release boundary

The 815 MB figure is the extracted PC source corpus, not an already-built Xbox release. The native XEX and full Aurora GameData package are still development targets. No playable first-release package is claimed at this stage.

---

# Current status — 2026-12-09 (original HD MAP corpus audit added)

## Original HD MAP corpus — full archive extraction and section validation PASS

- Workflow run **33** (`48146156379`), source commit `0bc77575f9dd747d1c04b33119e6bbe189a15a1f`: **SUCCESS**.
- The owner-pinned 23-volume `Stronghold HD.part*.rar` source set passed archive identity verification, RAR integrity test and extraction on the ephemeral CI runner.
- The audit discovered **104 original MAP files**: 29 mission-named maps, 27 user-created maps and 48 other named maps.
- All **104/104** files passed the production MAP container parser and decoded-section validation for section IDs **1001, 1002, 1003, 1036 and 1037**, including per-section CRC checks and the currently encoded schema/size invariants.
- Total source MAP file size: **66,302,169 bytes** (63.23 MiB). This is a corpus measurement, not a package-size target.
- Metadata-only report artifact: `StrongholdHD-original-map-corpus-metadata`, artifact ID `16208703109`, SHA-256 `0a3ccfcc9250a5cfdfd0441ff1c309b59af253c6b2d15137c8a0d9ad03491c62`. The report lists paths, byte sizes and PASS status; no extracted game assets were uploaded.
- Acceptance boundary: this proves the 104 MAP containers and the five currently audited section schemas decode and pass CRC in this corpus. It does **not** prove the original game's full semantic interpretation, campaign progression, object/AI behavior, or in-game rendering on Xenon.

## Current release boundary

The full native Xbox 360 port is still in development. Existing standard XEX is a diagnostic asset-probe/SHBE-MAP renderer, and the experimental PCRecomp closure remains a compile/link milestone—not a playable game. Continue with the next high-value asset corpus (GM1/TGX and video/audio inventory), then close the remaining runtime/SEH/indirect-call, Xenos, audio, input, campaign and physical-console gates. Keep all original source assets in the final GameData layout; do not inflate the XEX with embedded bulk assets.

---

# Current status — 2026-12-06 (supersedes earlier REV sections)

## Verified standard Xbox 360 build

- Repository: `l3xtownbeats/STRONGHOLD-XBOX360`, branch `main`.
- Fast Track run **4998** (`47659687669`), source commit `f76287d51ba0bc076c2301c26a6533c9a39c4831`: host tests PASS, GCC static analysis PASS, R101 PASS, source archive lock PASS, XSDK build and XEX2 inspection PASS.
- Standard `StrongholdHD.xex`: **851,968 bytes**, SHA-256 `7931fceb342cee7d792e1c3e6b0600759d8181d9bba2fcccd70029784145992c`. XEX2: Title ID `0x53545250`, two import libraries, three sections.
- Host tests include a sorted guest-address dispatch stress test that binds and invokes all **1,559** target addresses across game-code and import-stub ranges. The test passes.
- This standard XEX remains the native asset-probe / SHBE-MAP renderer. It is not a playable PC-game port. Xenia/runtime/physical-console validation for this exact build was skipped.

## PCRecomp full direct-call closure — compile/link milestone

- Exact PE32 source: `Stronghold.exe`, 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Full-closure workflow run **97** (`47659482710`), source commit `1597277d0e2ae65dbd571d7731ca5bd7102e23c5`: **1,559 reachable function entries**, 5,170 direct-call references, 1,446 unique direct targets and 627 indirect-call sites.
- Lifter gate: 1,559 attempted; 1,559 zero-TODO functions; 0 TODO; 0 translation exceptions. Generated C was 18,471,519 bytes (SHA-256 `edaf312f70cf284900c3fb9c7033b7d7a2a0f4bbfed5f83dcb162de0b761da50`).
- EH3 static audit and seed closure passed for 109 audited EH3 targets (105 aliases + 4 true function starts). This is metadata validation, not proof of correct exception-handler execution.
- Xenon PPC compilation and isolated XEX2 link passed. Experimental full-closure XEX: **8,392,704 bytes**, SHA-256 `92854df3caac9e7c39ca6fe7e85c8606c45cdc6a6403c8ac0c9e9d0ce80b2933`. The build log confirms both `main.c` and the sorted `recomp_dispatch.c` were compiled into the isolated target.
- XEX2 retail inspection passed for Title ID `0x53545250`, two import libraries and three sections. The link log notes three instructions that Xenia skips, so results through those functions are unreliable.
- Acceptance boundary: the closure report remains marked `LIFT_COVERAGE_ONLY_NOT_DIFFERENTIAL_NOT_PRODUCTION_LINKED`. This is a compilation/link result only. It does not show successful original-game runtime execution, DirectDraw presentation, campaign gameplay, Xenia rendering or physical-console operation.
- The metadata-only artifact is `15991174787` (ZIP digest `7b858ed7ec0856f44bb9f089fba04e6fd62ded5a05dc147a2797966c3ab3d262`). The actual closure payload/XEX upload step was skipped by the private-repository guard. **There is no downloadable closure XEX from this run.**

## JTAG package wiring

- `.github/workflows/strongholdhd-jtag-release.yml` now consumes the successful full-closure artifact `StrongholdHD-Direct-Call-Closure-Lift-<commit>`, not the diagnostic Fast Track XEX.
- The packager stages the exact original PE32 as `GameData/Stronghold.exe.bin`, retains original GameData, strips desktop Windows DLL/EXE files and enforces exactly one console executable: `StrongholdHD.xex`.
- JTAG workflow run **35** (`47660049037`) was skipped by the unchanged private-repository guard. The repository is public; no JTAG ZIP is available.

## Critical remaining port work

- Resolve the **627 indirect-call sites**: dataflow through IAT pointers, function pointers, vtables, callbacks and jump tables; direct-call coverage alone is not a complete execution graph.
- Validate HLE import implementations against the exact PE's ABI and runtime behavior, especially audio/video, DirectDraw and window/message integration. Static import-name binding is not runtime compatibility.
- Connect the PE guest execution loop to Xenos presentation and controller/event input. Existing DirectDraw surface emulation and presentation hooks are not yet evidence of a complete visible game.
- Integrate and verify the actual campaign start state, terrain/object semantics, construction, economy, units, pathfinding, combat, AI, save/load, music, speech and complete UI.
- Test the full-closure XEX in Xenia with visual/runtime evidence, then on physical Freeboot/RGH/JTAG hardware. Sustained performance, 1080p, Aurora launch, controller operation and soak remain unverified.

**Status:** standard diagnostic XEX2 build PASS; full 1,559-entry direct-call closure Xenon compile/link PASS on an isolated experimental target; **100% PC-to-Xbox 360 port and playable release NOT ACHIEVED**. No new downloadable XEX/JTAG package is currently available because binary publication is disabled for this public repository.

---



## REV.11 cross-check — CI and corrected SSOT boundaries (2026-12-03)

Latest repository head at this audit: `4c09819d0314c594d278e4a3b615f9a5d0cbece0`.

### CI evidence

- Host tests: PASS, run `47081678658`, code revision `a2127a8bc3dd362a8f5cd30c070b5c90a8b43031`.
- XEX2 build: PASS, run `47081678611`, same code revision; output `503,808` bytes; SHA-256 `0804b4d2336ca100f72671a2bbbbef84061cc92fcf9217e29354ab6b0c4630e7`. This hash belongs to that exact build revision, not a claim of console validation.
- Full original MAP/GM1 audit and CI cross-check: PASS, run `47081760834`, workflow revision `4c09819d0314c594d278e4a3b615f9a5d0cbece0`.
- Earlier audit run `47081676453` failed only at the geometry cross-check because its expected diagonal counters had not yet been added. The corrected run above passed. Run `47081710312` also failed the same geometry gate before the correction; do not count either as a passing audit.
- The workflow's GM1 summary reports 512/512 extension streams accepted by the current RLE decoder. This is a decoder-acceptance result, not a pixel-differential comparison against the external MIT converter.

### Sourcehold step 0 — reference comparison

The upstream MAP overview describes 1001 as a drawing/cache-like tile layer, 1036 as short terrain-roughness/patch data (with terrain meaning unresolved), and 1037 as earth/sand/grass texture data in SHC. The section-size table lists 1001/1036/1037 in SH as well as SHC and gives sizes consistent with this corpus. The upstream documentation warns that most semantic notes reflect Crusader and may differ in Stronghold 1.

Working verdict: this external description favors the broad M1 interpretation (1001 cache; 1036 roughness/variation; 1037 texture class/data) over M2. It does not prove Stronghold 1 semantics or individual 1037 bit meanings. T1 rejects direct 1036-to-GM1 indexing: LE 11/454 = 2.422907%; BE 2/454 = 0.440529%, both far below 95%.

T6's “OR decomposition into powers of two” is not discriminating evidence: every 8-bit integer has that decomposition by definition. T7 shows spatial autocorrelation, strongest for bit 1, but spatial correlation alone cannot distinguish a bitfield from a spatially coherent categorical texture map. M3 therefore remains unproven; do not name bit semantics or begin real-terrain mapping from T6/T7 alone.

### Geometry correction — the rectangle algebra is not the serialized topology

The CI geometry line is:

`tiles=80400, rows=400, screen_lattice=401x401, occupied_odd_parity=80400, diagonal_plus_edges=80000, diagonal_minus_edges=80000, diagonal_edges=160000`.

This is cross-checked against `xbox360/map_tiles.c`, not a rectangular-grid approximation. The serialized rows have lengths 2,4,...,400,400,...,2 (400 rows); the coordinate transform maps them into an occupied odd-parity diamond on a 401×401 screen lattice. The two diagnostic diagonal offsets each produce 80,000 pairs; total = 160,000 per map and 10,080,000 across 63 maps. A 400×201 rectangle predicts 160,199 pairs for the rectangular formula and is not the topology implemented by `map_tiles.c`. Thus the proposed algebraic identification `w=400,h=201` is not accepted as a geometry proof. The actual diamond-grid orientation/coordinate transform is the implementation-backed model.

T4 remains a diagnostic lattice comparison, not a claim about the original engine's traversal topology: 9,694,910/10,080,000 = 96.179663%; minimum anchor The Vipers Nest.map; maximum mission30.map.

### GM1 TYPE_TILE — corrected accounting terms

CI run `47081760834` reports:

- 512 TYPE_TILE entries; `data_start=17,496`; actual file size = computed file size = 366,384.
- Payload offsets are contiguous: 511 adjacent transitions, 0 noncontiguous entries, 0 payload-gap bytes.
- `sum_entry_sizes=max_entry_end=348,888`; `size_predicate=MATCH`.
- `bytes_after_512`: 512 entries; minimum 120, maximum 236, sum 86,744.
- 512/512 extension streams were accepted by the RLE decoder.

Important format correction: the 16-byte Image Header array is a separate table before `data_start`. The payload offsets and `entry_size` values address the data area after that table. Therefore `offset[i+1]-offset[i]` measures the payload span and, for the contiguous entries in this corpus, equals `entry_size[i]`; it does **not** include the 16-byte Image Header. Do not define `data_size=span-16` for this file layout. Cross-check:

`88 + 5120 + 8×512 + 16×512 = 17,496` (fixed header + palette + offset/size arrays + separate image-header table);

`17,496 + 348,888 = 366,384` (data start + contiguous payload area = actual file size).

The average payload span is `348,888/512 = 681.421875` bytes. Subtracting 16 from each span would incorrectly remove bytes from the payload while the 16-byte headers have already been accounted for before `data_start`. The CSV currently reports `entry_size` and `bytes_after_512`; future schema changes must use explicit names such as `payload_span`, `payload_size`, and `image_header_bytes=16`, without implying the header is embedded in the payload span.

The 30×16 rectangular canvas has 480 positions; the diamond mask has 256 visible RGB555 pixels = 512 bytes, leaving 224 transparent geometric positions = 448 bytes in the rectangle model. Those 448 bytes are not a stored padding block. The post-512 extension is 120–236 bytes and remains an RLE overlay stream; exact overlay composition still needs pixel-differential validation against the MIT reference decoder.

### Packaging invariant

The historical dual-executable packaging rule is retired. Current and future deployment folders and packages must contain exactly one executable: `StrongholdHD.xex`.

### Current gates

- G1: PASS.
- G2: parser and corpus structure pass; direct 1036 indexing rejected; broad section semantics remain provisional; 1037 bit semantics unresolved.
- G3: size/layout and RLE decoder-acceptance checks pass; exact overlay pixel composition/differential test remains open.
- G4: NOT PASSED — no verified 1036/1037-to-GM1 mapping or independent offline terrain render.
- G5/G5b: NOT PASSED — no real Stronghold terrain screenshot or 1080p console test.
- G6–G8: NOT IMPLEMENTED as complete game systems.
- Fuzzing, console soak, watchdog/UART exception evidence and hardware budgets: NOT VERIFIED.
- Physical Freeboot console, DashLaunch, Aurora, XBDM, UART and Xenia runtime: NOT TESTED.
- 100% working release: NOT ACHIEVED.


## REV.12 Fast Track — two-gate CI (2026-12-03)

Commit: `c4a5d8a6cd9fd9d3884aac206521e4ced3de81a2`.

Every push to `main` now runs exactly two parallel required jobs:

1. **GATE-A BUILD** — strict C17 host tests first (`-Wall -Wextra -Werror`), then pinned-XSDK XEX2 build. Host-test failure stops the job before the XSDK work. The pinned compiler cache is restored by exact XSDK revision.
2. **GATE-B SPOT-CHECK** — one original MAP plus the full 512-entry `tile_land8.gm1` table. It checks the MAP's seven typed layers, 1001/1036/1037 element sizes, serialized geometry, GM1 header/table/data-start, contiguous payload sizing, file-size predicate and 512/512 current RLE-overlay decoder acceptance. Extracted legal-format inputs are cached, so subsequent commits skip the 30-volume installer download and extraction.

The former `build-xbox360.yml`, `test-asset-probe.yml` and `inspect-cab.yml` workflows are now manual-dispatch only. Full 63-map analysis, model statistics, fuzzing and soak are milestone/manual jobs, not part of the per-commit loop.

### First verified Fast Track run

- Run `47084759797`: overall SUCCESS.
- GATE-A: host tests PASS; XEX2 PASS; 503,808 bytes; SHA-256 `0804b4d2336ca100f72671a2bbbbef84061cc92fcf9217e29354ab6b0c4630e7`.
- GATE-B: PASS; one original MAP passed all 7 typed layers and the 80,400-entry grid checks; sections 1001/1036 = 160,800 unpacked bytes (u16), section 1037 = 80,400 bytes (u8); GM1 512/512 TYPE_TILE records passed layout and size checks; 512/512 extension streams were accepted by the current RLE decoder.
- Initial run `47084547576` had BUILD PASS but SPOT-CHECK FAIL because the assertion mistakenly compared the GM1 tileset count (512 images) to the MAP's serialized tile count (80,400). The report showed the MAP's section 1001 contains 80,400 entries; the assertion was corrected to check section 1001's unpacked byte count. The corrected run above passed.

The spot-check deliberately does not rerun the 63-map global audit or T1/T2/T6/T7/T8 statistics on every commit. It also does not establish semantic mapping from MAP sections to GM1 images or pixel-perfect overlay equivalence. Those remain milestone gates G2–G4. XEX2 remains a diagnostic probe; no physical-console runtime claim is made.


## REV.16 Clean Fix — geometry SSOT and G3 boundary (2026-12-03)

This section supersedes any earlier wording that treated the 400×201 rectangle algebra as the MAP topology.

### Geometry SSOT — accepted

The serialized MAP rows are the diamond lattice implemented by `xbox360/map_tiles.c`:

- Row lengths: `2, 4, …, 400, 400, …, 2` (400 rows).
- Tile count: `2 × Σ(2k, k=1..200) = 80,400`.
- Screen-coordinate lattice: 401×401, occupied odd-parity diamond positions.
- Adjacent-row diagonal pair count: ascending `79,600`, central 400→400 transition `800`, descending `79,600`; total `160,000` per map.
- Across 63 maps: `10,080,000` diagnostic diagonal pairs.
- The rectangular 400×201 interpretation is annulled and must not be used.

This is a serialized-coordinate/implementation geometry result. It does not by itself prove the original engine's rendering traversal or terrain-to-GM1 lookup.

### Model ledger

- M2: rejected; T1 direct 1036→GM1 indexing is disproven.
- M3: unproven; T6 OR-decomposition is tautological for 8-bit values and is excluded as evidence.
- M1: retained as the working hypothesis because it best aligns with external section descriptions. Crusader/OpenSHC semantics are not proof of Stronghold 1 semantics. No terrain lookup table is approved yet.

### G3 — verified implementation boundary

Current `gm1_decode.c` exposes `stronghold_gm1_decode_tiles()`, which returns one tightly packed RGBA8 30×16 canvas per TYPE_TILE record. It decodes the 256 RGB555 diamond pixels (512 source bytes) and leaves the transparent canvas positions zeroed. It does **not** composite the post-512 RLE overlay stream into the tile image, nor does it render multi-part building groups.

The existing inspector's 512/512 result proves only that the current TGX RLE decoder accepts the 512 post-512 streams. It is not a pixel-equivalence result.

Independent reference inspected: `PodeCaradox/Gm1KonverterCrossPlatform`, MIT license, pinned source revision `8402c8ddd232739052ef1de059a031a7b59fdc90`. Its `TileObjectCodec.Render()` composes grouped building parts, including per-part ground diamonds and optional RLE overlays, into an object-sized ARGB1555 image. The UI project is not a suitable headless oracle; a milestone harness must reference the Core project and compare like-for-like render products. Preserve the MIT copyright/license notice if any substantial reference code is copied; preferred approach is to invoke the pinned Core project as an independent oracle without copying its implementation into the Xbox port.

G3 remains OPEN until a headless, reproducible comparison runs against the same 512 source entries and reports exact dimensions, per-pixel equality, mismatch counts, and deterministic diff artifacts. Comparing only the 512-byte ground diamond while ignoring overlays is insufficient. No G3 PASS is claimed in this revision.

### REV.16 current CI baseline

The repository head remains `b6066512551525c9bd1191d692ee1ca60009e87a`; latest verified Fast Track run remains `47084930411` (2/2 jobs SUCCESS). This is pre-REV.16 evidence only. No REV.16 commit or CI run is recorded by this note.

## REV.21 — AUTO-RELEASE LOCK (2026-12-03)

- Added repository-root `gates.status` as the machine-readable status ledger for G1–G10. A `closed` gate must carry a numeric successful GitHub Actions run ID; non-closed gates must not carry a closure run ID.
- Current ledger: G1 closed with historical successful evidence run 47077452215; G2–G10 pending. This does not claim G2/G3 or console acceptance.
- Added the fourth parallel `release-lock` job to Fast Track. It validates every closed gate against GitHub Actions run metadata and counts closed gates. The existing pre-N publisher now runs only when G1–G9 are not all closed.
- Added a v1.0 publisher path, gated on G1–G9 closed plus a successful full milestone contour. It is structurally fail-closed: if all G1–G9 are marked closed but `scripts/release-lock-milestones.sh` is absent or fails, v1.0 is blocked.
- **Important implementation boundary:** the full milestone runner is not yet present. Therefore REV.21 installs the ledger, validation lock, and final-publisher guard, but does not yet enable automatic v1.0. No final release can be published until the complete audit/pixel-diff/fuzz/soak runner is implemented and passes. Pre-N remains the only eligible release while gates are pending.
- Pre-N metadata now points to successful GATE-A/GATE-B jobs rather than incorrectly labelling those checks as pending. The diagnostic flavor remains `[DIAG]`; no playable-game claim is made.
- The lock checks successful run completion, but gate-specific scope still depends on the evidence/run ID entered when a gate is closed. Updating `gates.status` to close a gate without an appropriate successful evidence run is prohibited.


## REV.23 — SMOKE FIRST and machine-checked CLI contracts (2026-12-03)

### R11/R12 implementation

- Fast Track now starts with a dedicated `smoke` job. It restores the cached legal GM1/MAP inputs and runs a one-record TYPE_TILE fixture plus a one-MAP Aurora packaging fixture before BUILD, SPOT-CHECK, PREP-RELEASE, or the full G3 comparison can start.
- The one-record fixture preserves source record 0's 512-byte ground-diamond payload verbatim. It rewrites the GM1 entry count and first offset/size tables, retains one 16-byte image header, and intentionally omits the RLE overlay so this fast smoke isolates CLI/path/packager contracts; the full G3 run checks overlays.
- `dump_c_tiles` CLI contract is documented in its source header: `dump_c_tiles INPUT_GM1 OUTPUT_DIRECTORY`. The output argument is a directory. The tool accepts either the one-record smoke fixture or the full 512-record corpus.
- The smoke host test executes the exact workflow command string and checks that the same invocation is present in Fast Track. The smoke harness compiles and launches the real C exporter and the real Aurora packager; no mocked return code is used.
- `package_aurora.sh` documents its CLI as `package_aurora.sh INPUT_DIRECTORY OUTPUT_ZIP`; it checks that both XEX names exist and are byte-identical before ZIP creation. The same script is used by smoke and release packaging.
- Full G3 reference export is now a Fast Track job with `needs: [smoke]`. The standalone G3 workflow is manual-dispatch only, preventing a push-triggered heavy run from racing ahead of the smoke gate.

### PREP-RELEASE invariants

The historical dual-executable packaging rule is retired. Current and future deployment folders and packages must contain exactly one executable: `StrongholdHD.xex`.
- PREP-RELEASE downloads the build artifact, finds both XEX files at any directory depth, normalizes them into a known root, and repeats `cmp`. It uploads only this normalized pair for publication.
- Both pre-N and final packaging use the same tested `package_aurora.sh` tool. Pre-N publication still requires successful BUILD (A), SPOT-CHECK (B), SMOKE and PREP-RELEASE jobs; final v1.0 remains locked behind G1-G9 and the milestone runner.
- The smoke job is a prerequisite of BUILD, SPOT-CHECK, PREP-RELEASE and full G3. A red smoke prevents the expensive jobs from starting.

### Revision evidence and current truth

- `24382da24d9610124eacbaab814523568a6e0e84`: Fast Track run `47107806413` ultimately SUCCESS; G3 run `47107806477` ultimately FAILURE. At the earlier report snapshot both were queued. The 512/512 pixel-diff was not obtained.
- `5edf03ab484ad8499554a368b609962b7909af12`: Fast Track run `47108008418` SUCCESS; G3 run `47108008421` FAILURE. The diagnostic log identifies the first C export failure as record 0 (entry_size=688, width=30, height=17, parts=1, tile_y=1, direction=1, part_width=30). The pixel comparator did not run; pixel-equal count remains NOT MEASURED.
- REV.23 commits add the one-record fixture, CLI/packager scripts and smoke-first workflow dependency chain. Their CI results must be read from their own run IDs; no PASS is inferred from this note.
- Initial REV.23 infrastructure runs were cancelled while subsequent corrective commits landed; the final integrated run `47121778578` completed SUCCESS. Its SMOKE, GATE-A, GATE-B, G3, PREP-RELEASE and pre-N publisher jobs all completed SUCCESS. The v1.0 job remained correctly SKIPPED because G1-G9 and the milestone runner are not closed/passing.
- Final G3 evidence: 512/512 oracle records matched 512/512 C records; 258,240 pixels compared; `pixel_mismatch_records=[]`; `g3_closed=true`. Input GM1: 366,384 bytes, SHA-256 `b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7`. Oracle: `PodeCaradox/Gm1KonverterCrossPlatform` revision `8402c8ddd232739052ef1de059a031a7b59fdc90`. G3 gate is now CLOSED on successful run `47121778578`.
- Current ledger: 2/11 closed (G1 historical, G3 run `47121778578`); G2 and G4-G10 pending. G2 Sourcehold semantic mapping remains OPEN. No physical Xbox 360 console runtime is claimed.

### ERROR LEDGER

1. **Argument directory vs argument file — `dump_c_tiles`.** Run `47088591989` exposed that the output parameter contract had not been tested before a full run. Corrected by making the second argument explicitly an output directory, creating it with `mkdir -p`, and adding R11/R12 one-record real-process smoke coverage.
2. **XEX nested under artifact directory.** PRE-RELEASE previously assumed a fixed artifact root and could miss XEX files in nested paths. Corrected by recursive discovery, normalization into a known directory, and mandatory byte-for-byte `cmp` on every build/release preparation.

### REV.23 limitations

The smoke gate is intentionally fail-closed. The one-record smoke validates real CLI execution, output-directory handling and packaging; it is not itself a pixel-equivalence test. Full G3 pixel equivalence is separately closed by run `47121778578`. Sourcehold G2 semantic closure, console acceptance and v1.0 authorization remain unproven.



## REV.24 — Sourcehold G2 evidence cross-check (2026-12-03)

### Result: G2 remains OPEN; no semantic mapping is promoted to implementation

A fresh primary-source cross-check was performed against the Sourcehold map-format documentation and the Sourcehold engine repository:

- `sourcehold-wiki/Map-sections-overview.md` classifies section 1001 as a drawing/cache-like layer, 1036 as terrain-roughness/patch data (the terrain meaning is explicitly marked mysterious), and 1037 as earth/sand/grass texture data **in SHC**. The same document warns that most semantic notes reflect Crusader and may differ in Stronghold 1.
- `Section-1036.md` describes visible texture glitches after wiping the section, while some green/shadowed tiles remain correct and placing a building can refresh them. This is observational evidence of a terrain-texture/update role, not a byte-to-GM1 index definition.
- The upstream `Sourcehold` engine repository describes itself as an early-stage reimplementation and explicitly says it is not intended to be a 100% accurate source port. It cannot be treated as an authoritative executable oracle for exact SH1 semantics.
- The repository's earlier T1 result remains decisive against direct 1036-to-GM1 indexing: little-endian 11/454 (2.422907%) and big-endian 2/454 (0.440529%), both far below the 95% threshold.
- T6's bitwise-OR decomposition remains tautological for 8-bit values; T7 spatial autocorrelation remains non-discriminating between a bitfield and a spatially coherent categorical texture map.

### Accepted conclusions

1. Keep 1001 as a likely draw/cache or object-overlay layer; do not treat it as the primary terrain-class map.
2. Keep 1036 as a terrain-roughness/patch/update-related candidate. Do not assign individual bit or word meanings.
3. Treat 1037 as a candidate terrain texture/class field based on SHC documentation only. Its exact Stronghold 1 meaning and value-to-GM1 mapping are unverified.
4. Do not generate a production terrain lookup table, render terrain from guessed IDs, or close G2 based solely on cross-game wiki notes or statistical correlations.

### Closure evidence still required

G2 requires a reproducible SH1-specific correlation using known ground-truth terrain: multiple controlled map edits or paired source maps, exact per-tile section diffs, independently identified terrain/texture outcomes, and a validated 1036/1037-to-resource lookup with held-out-map verification. A successful CI run that only parses the sections or validates their lengths is not sufficient.

### Primary sources

- Map section overview: https://github.com/sourcehold/sourcehold-wiki/blob/master/Map-sections-overview.md
- Section 1036 observations: https://github.com/sourcehold/sourcehold-wiki/blob/master/Section-1036.md
- Sourcehold engine project and accuracy disclaimer: https://github.com/sourcehold/Sourcehold

**Gate ledger unchanged:** G1 and G3 closed (2/11); G2 and G4–G10 pending. This update records a research cross-check, not a gate closure or a playable-game claim.


## REV.26–REV.27 — DISTRIBUTION and R14 release-source policy (2026-12-03)

### R14 — the only official download source

- Official builds are published **only as assets attached to this repository's GitHub Releases**. Third-party mirrors/file hosts are not official and must not be announced as download links.
- A download may be called available only after the corresponding GitHub Release and asset exist.
- Release notes contain SHA-256 values for every separately attached release asset. RELEASE_ASSET_SHA256.txt accompanies the release, and the archive contains its own payload SHA256SUMS.txt. The archive cannot contain its own final hash; the GitHub Release description is the external hash anchor.
- PRE-N/diagnostic publication is disabled in Fast Track. PREP-RELEASE now stages and validates the legal distribution package as a CI artifact only; staging is not a public download.
- publish-final-release is the only active publisher and can publish only to GitHub Releases after G1–G9 and the complete milestone contour pass. A missing Release asset is never described as downloadable.

### F-1 — XEX2 distribution (current format)

- F-1 is the only supported package format while M-GOD is pending. The pinned XSDK tools/elf2xex.py is the XEX2 packaging tool invoked by xsdk_add_xex.
- The project TitleID has one SSOT definition: xbox360/title-id.cmake (0x53545250). CMake uses this constant and the XEX2 inspection gate verifies the execution-info TitleID against it.
- A pinned-source patch removes the optional DbgPrint call from XSDK's log path. File/UDP logging remains available; this prevents the title from importing the debug-only kernel DbgPrint export.
- `tools/release/inspect_xex2.py` expands the XEX2 image, enumerates PE sections, decodes imported kernel/XAM ordinals against the pinned XSDK catalogue, and rejects unexpected import libraries and debug/devkit imports. Current CI inventories only the canonical `StrongholdHD.xex` release binary.
- Fast Track builds and checks hello-xenos.xex **before** building the game XEX. The console-side hello-xenos launch remains a manual first-boot acceptance item; CI does not claim that it booted on a physical Xbox.
- The XEX2 is unsigned by design for FreeBoot/RGH/JTAG. This is expected for the target; no retail signature is claimed.
- Folder-launch checks for Aurora, XeXMenu, and DashLaunch Default are listed in FIRST_BOOT_ACCEPTANCE.md; they are not marked PASS until observed on hardware.

### F-2 / M-GOD — explicitly not available

- M-GOD is added as a separate optional delivery-format milestone in gates.status. Current state: **PENDING**.
- A real, comparable scene GOD sample has not been supplied/audited in the project evidence. The container layout and metadata are therefore not guessed or synthesized.
- M-GOD closure requires the one SSOT TitleID, a sample hash/provenance record, structure and metadata comparison against that real sample, a successful GOD build and console mount, plus extracted inner-XEX cmp=0 against F-1. The machine ledger rejects M-GOD closure without sample/package hashes, xex_cmp=0, mount evidence and a successful CI run.
- Until that evidence exists, no GOD asset is built or attached. The release README's section 2.2 explicitly says GOD is unavailable; only F-1 XEX2 may be used.

### Release archive composition and legal asset boundary

The F-1 archive builder `tools/release/package_distribution.sh` creates the canonical `StrongholdHD-XEX2-FreeBoot.zip`, containing exactly one executable, `StrongholdHD.xex`, plus documentation and integrity manifests.
The historical dual-executable packaging rule is retired. Current and future deployment folders and packages must contain exactly one executable: `StrongholdHD.xex`.
- installation README.md;
- CHANGELOG.md;
- internal SHA256SUMS.txt.

The Release attaches the single primary XEX2, its ZIP distribution, CHANGELOG and checksum inventories. The README documents the FreeBoot path `Hdd1:\\Games\\StrongholdHD\\`, requirements, current capabilities and known unimplemented systems, legal asset handling, and the M-GOD condition. No Aurora plugin is included; the project does not own it.

**Excluded from every release archive:** the original game's data\ directory and gm\, gfx\, gfx8\, fx\, maps\, help\, binks\, stronghold.mlb, and sh.tex. Users copy these only from their own legal installation. Ripped/proprietary assets are not added to the release package.

### First-boot acceptance additions

FIRST_BOOT_ACCEPTANCE.md records manual hardware checks:
- hello-xenos.xex is the first XEX to be run before the Stronghold game XEX;
- deployment from `Hdd1:\\Games\\StrongholdHD\\` using `StrongholdHD.xex` must launch;
- after M-GOD closes, the GOD package must mount and launch as a normal game tile, and its extracted XEX must match F-1 byte-for-byte.

No console check is marked complete solely because CI built or inspected an XEX.

### ERROR LEDGER — link substitution

**"Download link" substitution / phantom pre-N:** a URL outside this repository's GitHub Releases violates R14. Do not invent a URL or announce a release asset that does not exist. During REV.21 packaging failures the accurate wording was "publication awaits CI"; the same wording is required whenever a release has not actually been published. CI artifacts are staging/evidence, not official download links.

### REV.27 CI requirements

- The build host-test suite runs the XEX2 distribution packager against a minimal fixture and checks archive contents, legal-asset exclusion, cmp=0, and SHA-256 manifest integrity.
- PREP-RELEASE must normalize the XEX pair recursively, run cmp, package F-1 from the approved README template, and stage all release assets plus an external SHA-256 inventory.
- The final publisher downloads that exact staged package, re-verifies cmp and every listed hash, then attaches the files to GitHub Releases. It must not publish to any other host.
- The diagnostic pre-N publisher remains disabled. The v1.0 publisher remains locked by G1–G9 and the full milestone runner. M-GOD is optional for F-1; if pending, the release explicitly omits GOD.

**Gate status unchanged:** G1 and G3 closed (2/11); G2 and G4–G10 pending. M-GOD pending. XEX2 builds/import inventories are not physical-console acceptance. No GOD package and no completed playable-game release are claimed.


## REV.27.1 — Full milestone runner implemented, final release still locked (2026-12-03)

- Added scripts/release-lock-milestones.sh and tools/release/milestone_runner.py.
- The runner is fail-closed: it requires G1–G9 (including G5b) to be closed, requires a commit-bound evidence/final-milestone.json, verifies the SHA-256 of every gate report, console evidence file and release artifact, and rejects path traversal or stale commit IDs.
- The manifest requires real Stronghold 1 paired terrain edits and a held-out render check; 512-entry GM1 pixel comparison with zero mismatches; fuzzing with ASAN/UBSAN; PASS records for terrain/MAP/GM1/graphics/buildings/units/menus/input/save-load/audio/video; physical FreeBoot/RGH/JTAG first-boot results; 1080p coverage; at least eight hours of zero-error console soak; and hashed screenshots/logs.
- On a complete manifest, the runner reruns strict C parser tests, the paired-MAP diff contract, the evidence-validator unit tests, and the legal XEX2 distribution-package test. It emits build/milestone-runner-report.json only after all checks pass.
- Fast Track now tests the runner itself. The release-lock job checks out its complete source/test dependencies and invokes it only after G1–G9 close. The final publisher additionally requires the explicit release_lock.final_release_allowed=true authorization bit, all G1–G9 closed, a successful milestone run, and the current build/package jobs.
- The manifest is intentionally absent today. No PASS is fabricated. Current truth remains G1/G3 closed and G2/G4–G9 pending; G10 pending; M-GOD pending. No physical-console launch, 1080p acceptance or soak has been recorded. v1.0 remains blocked.


## REV.29 — EVIDENCE GATE (2026-12-03)

### R15 — machine-validated evidence is mandatory

Every gate closure requires a machine-validated evidence bundle; a narrative declaration or visual inspection alone is not closure evidence. For G2, the required bundle is defined by `tools/release/validate_g2_evidence.py` and includes original Stronghold 1 (2001) editor MAP pairs (baseline/edited), independently captured screenshots, all three comparator CSV reports (`sections.csv`, `changed.csv`, `focus.csv`), SHA-256 verification of both MAP files in every pair, repeated independent examples for each visible outcome, and a held-out pair not used to devise the mapping rule.

The four validator unit tests are part of the Fast Track host-test suite. Synthetic fixtures test validator behavior only; they are never G2 evidence and cannot close G2.

### R16 — one-time holdout discipline

A held-out pair is inspected once, after the candidate rule has been frozen. Once its outcome is revealed, that pair is consumed and must be reclassified as training evidence; it must not be repeatedly reused to tune the rule. Every subsequent independent validation requires a newly created held-out pair from the original Stronghold 1 editor. Record the consumed pair ID and first-use revision in the evidence history so the same holdout is not silently recycled.

### G2 VALIDATOR job and current result

- Validator: `python3 tools/release/validate_g2_evidence.py <evidence-root>`.
- CI unit tests: 4/4 PASS in Fast Track run `47133168753`; overall workflow SUCCESS.
- Run `47133168753`: SMOKE, G3 reference, GATE-A host tests/XEX2, GATE-B spot-check, PREP-RELEASE and RELEASE-LOCK all SUCCESS. Both publishers were correctly SKIPPED.
- The CI run proves validator tests and the existing build checks pass. It does **not** contain the user's original-editor paired-MAP evidence and does not close G2.
- G2 status: **AWAITING USER DATA** (machine ledger remains `pending`; no closure run ID).

### Exact G2 input required from the user

Create in the original Stronghold 1 (2001) map editor:
1. At least three independent training MAP pairs, each made from a baseline copy and a separately saved edited copy after one controlled landscape/terrain operation.
2. At least two independently identified visible terrain/texture outcomes, with at least two independent training repetitions per outcome.
3. At least one fresh held-out MAP pair, not used to formulate the mapping rule, plus one frozen prediction before its screenshot/outcome is inspected.
4. For every pair: original MAP files before/after, editor/game version, map name, exact operation, visible outcome, screen-tile bounds, and a screenshot showing the edited region.
5. The three CSV outputs from `diff_stronghold_maps`: `*.sections.csv`, `*.changed.csv`, and `*.focus.csv`; include baseline and edited SHA-256 values in `g2-evidence.json`.

Run the validator on the complete evidence directory. A green validator is necessary but not sufficient: G2 closure additionally requires semantic review and agreement with the Sourcehold/OpenSHC cross-check. Any disagreement goes through T7/T8 as one stage; T6 is not revived.

### Pipeline — STEP 2 (P0, G2 evidence boundary)

(a) User creates the original-editor training pairs and a fresh held-out pair listed above. (b) The machine validator checks hashes, screenshots, three CSVs, independent repetitions and held-out prediction under R15/R16. (c) In parallel, compare the proposed interpretation with `sourcehold-maps`/OpenSHC as corroborating evidence. G2 closes only when the evidence validator passes **and** the Stronghold 1 semantic interpretation agrees with the Sourcehold cross-check. A discrepancy triggers T7/T8 in one stage; do not revive T6.

### Required status-report format

1. Overall gate ledger and release-lock status.
2. STEP 2 G2 validator status: `PASS`, `FAIL`, or `AWAITING USER DATA`. If awaiting, enumerate the missing original-editor MAP pairs, screenshots, CSV reports, hashes and held-out prediction.
3. STEP 3–4 status and actual CI evidence.
4. Console acceptance status, clearly separating CI build from physical hardware results.

### ERROR LEDGER — declarative gate closure

**Declarative gate closure / visual-only confirmation:** before R15, a visual comparison or narrative statement could be mistaken for sufficient evidence. Prevention: only the gate-specific machine validator plus required independent semantic review can close a gate. For G2, the held-out prediction and one-time holdout policy are mandatory; synthetic fixtures are validator tests, never evidence.

### REV.29 CI truth and release lock

Fast Track run `47133168753` completed SUCCESS on commit `b5a37db430620c442d2ada7858e68e1c38120166`. The G2 validator's four synthetic unit tests ran in GATE-A host tests. This is validator-infrastructure PASS only. G2 remains pending/awaiting user evidence; G1 and G3 remain the only closed gates (2/11). G4–G10 remain pending. M-GOD remains pending. No physical Xbox 360 test is claimed. The v1.0 publisher was SKIPPED and `release_lock.final_release_allowed=false`; v1.0 remains unavailable.


## REV.33 — FULL ARSENAL lane update

- B10 C1-SCAN: implementation added; Sourcehold MAP preview parser is pinned to `4f54a802b622180aab99e2767d8f27b723429def`. CI must prove exactly 63 maps and publish per-map preview statistics before marking complete.
- B11 C2-INTEGRATION: pinned GM1 reference tests added at `8402c8ddd232739052ef1de059a031a7b59fdc90`; waiting for workflow evidence.
- B12 C3-INVARIANTS: native scan extended to emit full 256-value histograms for sections 1037 and 1045. No height threshold is approved before histogram review.
- G2 remains pending authentic original-editor pairs. G4 and later gates remain pending. No production MAP→GM1 mapping is introduced.


## Display and visual-quality profile (2026-12-04)

- Runtime frame: 1280x720 through the pinned XSDK `XSDK_DISPLAY_720P` path.
- Output: the XSDK scaler follows the dashboard's configured progressive output timing, including 1920x1080 where configured. The runtime log now records render size, output size, interlace and widescreen state as `DISPLAY_PROFILE`.
- This is **720p internal rendering scaled to a 1080p output**, not native 1920x1080 rendering. The pinned XSDK revision does not export `XSDK_DISPLAY_1080P`; the port will not invent that enum or patch unverified display register logic.
- Full-screen SH1_Back / splash / frontend background images use Xenos bilinear filtering in hardware. GM1 tiles, terrain, atlas pages, font and UI resources retain point sampling.
- Offline artwork conversion uses the 1280x720 RGBA8 SHBE budget: Lanczos downscale only, aspect ratio preserved, letterbox rather than crop, no runtime image decode. A 1920x1080 RGBA8 frame is 8,294,400 bytes before headers and exceeds the 8 MiB single-read budget; therefore it is not shipped as an uncompressed RGBA8 SHBE.
- Output timing detection is instrumentation, not proof of a 1080p physical-console test. G5/G5b remain open until Xenia and FreeBoot evidence is attached.


## REV. current — 2026-12-08 Cuphead360 reference + latest Mission 1 build evidence

Source commit: `fe9f1f2eccbba874408d8ce7eb751a574021fcd9`.

### Latest CI evidence

- Fast Track run **5194** (`47953239899`): smoke harness PASS; owner-authorized 73-RAR source archive lock PASS; GATE-A host tests PASS; GCC static analysis PASS; R101 PASS; pinned XSDK build PASS; XEX2 retail inspection PASS.
- Latest standard XEX2: `StrongholdHD.xex`, **884,736 bytes**, SHA-256 `1f7699e18a66634fd202bc54af5ec685654632b6e9c306ae149e00c56f3334f5`; Title ID `0x53545250`, two import libraries, three sections. R101 reports 257 source files, one XEX, 84 imports, zero NAND/flash references.
- Xenia Canary inline smoke: the process remained alive for 14 seconds and was then deliberately terminated by the CI timeout. This is a **14-second process-survival smoke only**; it is not evidence that the original PE guest reached gameplay, rendered a valid frame, or passed functional tests. Xenia scanner reports 32 unsupported/skipped instructions; behavior through affected functions remains unreliable.
- The same workflow compiled an explicitly experimental startup-slice target: **929,792 bytes**, SHA-256 `b692fb8de5ac087481c78a0f1ddf98da34589017a286f6cec6935a1a331fd2cd`. The output was deleted after validation and is not the production XEX.
- Mission 1 workflow run **286** (`47953239972`): XSDK XEX2 build PASS; Aurora folder/ZIP staging PASS; XEX size/hash match the latest standard build above. Staged Aurora ZIP SHA-256: `08069784edf69ff0f53d6aa49c87acc0bae120e93df41acaf7e1fcc2daf70352`. The package contains a development XEX and placeholder for user-supplied original data; it is not a full campaign/gameplay release. Upload was skipped under the public-repository binary-payload guard, so no downloadable CI artifact is available from this run.

### Cuphead360 reference audit

- Added `CUPHEAD360_REFERENCE_AUDIT_RU.md` (commit above). It records the verified Unity/C# → NativeAOT/WASM → w2c2/C → xSDK/XEX2 architecture, offline resource conversion, hardware telemetry, trace-driven read-ahead, PPC hot/cold layout, and release limitations.
- Adopted its engineering practices only: explicit guest/platform ABI boundaries, host oracle plus console telemetry, measured read-ahead, measured PPC layout, and scene-by-scene acceptance. Unity/C#-specific Mono.Cecil and WASM conversion are not applicable to Stronghold's native x86 PE32.

### Current acceptance boundary

The new evidence improves build and smoke coverage but **does not establish a playable PC-to-Xbox 360 Stronghold port**. Original PE32 execution, indirect-call closure, complete Win32/DirectDraw semantics, valid gameplay rendering, audio, input, saves, campaign systems, physical RGH/JTAG testing, and soak remain open. No official release asset is published. Do not describe the 14-second Xenia survival check or Mission 1 package staging as 100% compatibility.


## REV. current — 2026-12-08 PC-to-Xenon prior-art review

A scoped review of the owner-supplied PC-to-Xbox 360 ports and related open tooling has been added:

- `docs/XBOX360_PC_TO_XENON_PORTING_PRIOR_ART_RESEARCH_2026-12-08.md`
- Covers Isaac360, Crab360, Spire360, Balatro360, Clover360, Skate3Recomp-Plus, the xSDK/Vulkan4Xenon stack, historical libSDLx360, and the GTA III/Vice City, Fallout 2 and HoMM3 HotA community examples.
- Decision: retain the source-hash-pinned PCRecomp + bounded x86 guest runtime + XSDK/XEX2 architecture. The Unity/WASM and Lua replacement-engine pipelines do not match this native PE32 target. GTA/FO2 are useful source-port/reconstruction references; the exact HotA Xbox build's underlying engine remains publicly unverified.
- Stronghold-specific priorities: (1) indirect CALL/jump closure and exact SEH/HLE semantics; (2) differential proof of PE entry → CRT → WinMain → first game-loop iteration; (3) a real Xenos-presented game frame; (4) independent input/audio/save/load/campaign slices; (5) real RGH/JTAG soak evidence.
- G2 remains OPEN until genuine paired edits from the original Stronghold 1 editor and the complete hashed evidence bundle are supplied. Further repository searching cannot substitute for those controlled editor experiments.

This review is research and planning evidence only. It does not change `gates.status`, close any gate, create a playable XEX, or claim physical-console acceptance.


## REV. current — 2026-12-08 Claude Code console-port workflow

Added a project-specific agent workflow based on public Xbox/PlayStation port repositories and current Claude Code documentation:

- `docs/CLAUDE_CODE_CONSOLE_PORT_WORKFLOW_RESEARCH_2026-12-08.md`: research on the agent loop, skills/MCP/hooks/subagents, Crab360's Claude instructions, xSDK's hardware-evidence rules, Spire360/Clover360 handoff patterns, console-skill/universal-ps2-recompiler workflows, REA/Ghidra bridge and the Stronghold-specific specialist lanes.
- Root `CLAUDE.md`: concise session entry point, architecture lock, gate/evidence rules, source integrity, parallel-work boundaries and verification hierarchy.

Commits:
- Research: `d70c4e4a72e24ce8f5be82c562e432bbefd51818`
- Project instructions: `f90a12ab9e56f308e3f1cd96a9b42df49fe31a82`

This is an agent-workflow/documentation change only. No game code, XEX, data assets or gate status was changed. The current gate ledger remains fail-closed; all acceptance states remain as recorded in `gates.status`.


## REV. current — 2026-12-09 full-port technology mandate and reference-study journal

### Owner requirements (locked)

- Target is a complete playable Stronghold HD / Stronghold (2001) Xbox 360 port for Freeboot/RGH/JTAG and Aurora, not a demo, loader, renderer-only sample, or tiny placeholder XEX.
- Preserve the complete owner-supplied original game corpus and all required materials. The owner's approximate full-source size estimate is about 800 MB; this is a planning estimate, not yet a verified extracted-file manifest or final package-size requirement.
- Do not remove campaigns, maps, textures, models, UI, music, speech, sound effects, videos, or other required content to make the package smaller. Convert/repack only where required for Xenon/Xenos/FATX compatibility, with source hashes, output hashes, and a reversible manifest.
- Final deliverable must include native XEX2, complete game data, controller support, Russian localization, Aurora-ready layout, installation instructions, and evidence from functional testing. A successful compiler/linker run is not gameplay acceptance.

### Prior-art study scope and evidence boundary

The owner supplied the Reddit community index (https://www.reddit.com/r/360hacks/comments/1xtyvzj/every_xbox_360_port/) and directed that all accessible ports be studied. The index is a discovery list, not a technical verification source. Names mentioned in the conversation (including Balatro360, Cuphead360, Among Us, Sonic Mania/RSDKv5, Shipyard-based N64/GameCube projects, GTA ports, Half-Life, Quake 3, Fallout, Garry's Mod, and other entries) are research candidates only until each exact repository/revision/build/test evidence is inspected. Do not mark the entire list fully audited from the index alone.

Existing verified repository research that must be reused rather than duplicated:
- CUPHEAD360_REFERENCE_AUDIT_RU.md: Cuphead360 release v1.0.1 and source revision audit. Confirmed Unity managed-code → NativeAOT/WASM → w2c2/C → xSDK/XEX2 architecture, offline asset conversion, telemetry, trace-driven read-ahead, PPC hot/cold layout, and limitations. Adopt engineering practices only; Unity/Mono.Cecil/WASM asset pipeline is not a direct Stronghold converter.
- docs/XBOX360_PC_TO_XENON_PORTING_PRIOR_ART_RESEARCH_2026-12-08.md: scoped PC-to-Xenon prior art including Isaac360, Crab360, Spire360, Balatro360, Clover360, Skate3Recomp-Plus, xSDK/Vulkan4Xenon, historical libSDLx360 and selected GTA/Fallout/HoMM examples. Its architecture decision remains applicable.
- docs/CLAUDE_CODE_CONSOLE_PORT_WORKFLOW_RESEARCH_2026-12-08.md: agent workflow, specialist lanes, hooks/skills/MCP/subagents and evidence discipline.
- EXTERNAL_REFERENCE_AUDIT.md and SOURCE_LOCK.json: pinned Stronghold format/logic references and license boundaries.

### Technology and tooling policy

Use modern tools where they materially improve correctness, throughput, reproducibility, or target performance. Select by measured fit; do not add fashionable frameworks as dependencies without proof.

1. Reverse engineering and binary analysis: Ghidra (PPC/x86), IDA Free/Pro where available, radare2/rizin, Capstone/Keystone, PE parsers, objdump and deterministic disassembly. Build an address-indexed evidence database for functions, xrefs, imports, indirect calls, jump tables, vtables, callbacks, SEH frames and global state. Preserve exact PE32 SHA-256 and address mapping.
2. Recompilation: continue pinned PCRecomp/x86-to-PPC Xenon lifting as the primary candidate for the original native x86 PE32. Add differential tests for every lifted instruction family, flags, x87/SSE assumptions, calling convention, stack layout and exception behavior. Investigate static translation, dynamic recompilation or hybrid interpretation only as bounded experiments with benchmarks and semantic parity; do not replace the proven XSDK toolchain without a measured win.
3. Runtime/HLE: implement only evidenced Win32/CRT APIs and exact ABI semantics. Track import thunks, GetProcAddress results, TLS, heaps, critical sections, threads, files, timers, messages and exception dispatch. Never turn unknown calls into silent no-ops. Keep guest memory protection/range validation and deterministic fault traces.
4. Graphics: map the actual Stronghold DirectDraw/Direct3D usage first. Build a host reference renderer/oracle and a separate Xenos backend using the pinned XSDK GPU interfaces; assess Vulkan4Xenon only as a renderer/backend reference, not as proof that a desktop Vulkan application can run unchanged. Validate surfaces, palettes, blits, z/order, scaling, alpha, texture formats, batching, synchronization and frame pacing against screenshots/golden captures.
5. Assets and storage: maintain immutable source manifest; create offline converters for the real Stronghold formats (MAP, GM1, TGX, fonts, audio and other discovered formats); validate round-trip or differential output. Preserve full content. Design FATX-safe paths and bounded chunked packs based on measured I/O limits; no runtime decompression/decode until profiling proves acceptable. Use read-ahead from captured mission traces, not speculative loading of the entire corpus.
6. Audio/input/platform: implement audio through native Xbox 360 audio facilities with format-specific validation and latency/underrun telemetry. Map mouse/keyboard RTS actions to controller through a remappable focus/cursor/selection/command model; preserve keyboard/mouse support where feasible via USB. Keep input, audio, filesystem and renderer behind explicit guest/platform ABI boundaries.
7. Build/CI/quality: pinned XSDK + CMake/Ninja + reproducible compiler/linker flags; host unit/property/fuzz tests; differential asset tests; static analysis; sanitizer-enabled host harnesses; deterministic fixtures; XEX2 inspection; Xenia Canary smoke/functional runs; physical RGH/JTAG validation. CI artifacts must include logs, hashes, manifests, screenshots/frame captures and test summaries. A green host build is not console acceptance.
8. Performance: instrument CPU logic, draw-list build, GPU submission/present, memory, asset misses, I/O, audio and input. Optimize hot/cold PPC layout, branch ranges, cache locality, allocations, batching and read-ahead only from target measurements. Define budgets before optimizing.

### Execution sequence (current plan)

P0. Unblock original guest execution: inspect exact disassembly around current faulting CRT SEH handler 0x0053F3E0; resolve the active exception frame and x86 handler ABI from instructions and metadata; fix the root cause with tests. Then prove PE entry → CRT initialization → WinMain → first stable game-loop iteration under differential tracing.
P1. Close indirect control flow: indirect CALL/JMP, IAT pointers, vtables, callbacks and jump tables; establish runtime target provenance and fail-closed unresolved-target reporting.
P2. Complete required Win32/CRT/HLE semantics and thread/TLS/heap/SEH behavior; test each API contract against host fixtures and observed guest traces.
P3. Reach the first genuine gameplay frame: connect the original renderer path to Xenos; compare against host/reference captures; establish stable frame presentation.
P4. Integrate controller/input, audio, filesystem, saves and full resource conversion while preserving the full original corpus.
P5. Validate campaign/menu/map/building/economy/units/pathfinding/combat/AI/tutorial/localization and long-session stability scene by scene.
P6. Package complete Aurora-ready release with manifests, hashes, Russian instructions and no proprietary assets in public Git. Run Xenia functional tests and physical Freeboot/RGH/JTAG acceptance/soak.

### Current blockers and truthful status

The most recent documented full-closure runtime fault is an access violation at guest EIP 0x0053F3E0 in the CRT SEH handler. The existing diagnostic standard XEX is not the full game. Previous PCRecomp work established direct-call lift/compile/link coverage but left 627 indirect-call sites and did not establish stable gameplay. Full Win32/DirectDraw behavior, Xenos gameplay rendering, audio, input, saves, campaign systems and physical-console validation remain open. No 100% playable release is claimed.

This journal entry records the owner mandate, research sources and engineering plan. It does not mark unverified ports as audited, change acceptance gates, or claim that a build/test ran.


---

## REV.12 — Technology survey and full-port engineering plan (2026-12-09)

See [`docs/XBOX360_PORTING_TECHNOLOGY_SURVEY_2026-12-09.md`](docs/XBOX360_PORTING_TECHNOLOGY_SURVEY_2026-12-09.md) for the complete research framework, candidate-port audit matrix, modern methods/tooling strategy, Stronghold-specific sequence and acceptance gates.

### New exact runtime evidence to investigate

- The latest known Xenia full-closure execution faulted at guest EIP `0x0053F3E0` with access violation `0xC0000005`; the dispatch trace reached it from guest VA `0x0053818B`.
- `0x0053F3E0` is identified in the current SEH source as a local CRT handler. A probe update added this exact address to disassembly targets (commit `1195b717e702e13f422b2edd3c0bcef590630df5`); a regression test covers the target (commit `ddd2874db002dc7747fea77a9de71ad1002212d2`).
- The actual disassembly must be inspected before modifying handler dispatch. The crash is not yet fixed.

### Release requirements clarified

The deliverable is the complete Stronghold HD game with the owner-estimated approximately 800 MB original content corpus preserved. No placeholder, diagnostic-only renderer, launcher-only XEX, or arbitrary asset trimming qualifies. The final installed size may vary with conversion and packaging. Required acceptance includes campaigns, maps, game systems, assets, Russian localization, controller, audio, saves, Xenia regression and physical Freeboot/RGH/JTAG testing.

### Survey maturity

The Reddit "Every Xbox 360 Port" post is a discovery index. Candidate projects are categorized in the survey by source-port, recompilation, emulator, compatibility-layer, wrapper, engine recreation or native-homebrew methodology. **The repository-level audit of every listed project is not yet complete**; no unverified technique is described as proven or directly reusable.

### Current status remains

A full playable port has NOT been achieved. The 1,559-function PCRecomp direct-call closure is compile/link evidence only; 627 indirect-call sites and the runtime/SEH fault remain key blockers. The standard 851,968-byte XEX is a diagnostic renderer, not the game. No complete downloadable release is available.


---

## REV.13 — Текущий runtime/CI статус (2026-12-09, supersedes REV.12 fault note)

### Исправленная актуальная точка остановки оригинального PE32

- Более поздний Full Closure Xenia run #594 (48341233303, исходный commit 0f8badacce1071e01e9b1b5eba83f15cf6577772) уже прошёл ранее исследованный участок CRT SEH и завершился на динамически вызванной PE32-функции 0x00550E66, exception=0xE0000003.
- CFG подтверждает отдельную функцию start, 22 байта / 6 инструкций; точные байты: b9e0146401e8ea1dfeff687a175500e82835feff59c3.
- Вызов пришёл через runtime dispatch trampoline; это не прежний SEH-handler fault 0x0053F3E0. Утверждение REV.12 о нём как о последней известной точке падения устарело.
- Root 0x00550E66 уже добавлен в runtime_dispatch_seeds с byte-exact проверкой оригинального PE и обязательным inclusion в zero-TODO closure вместе с 0x0054E201 и 0x0054E226.

### Снятая CI-регрессия

- На main commit 1cf645c394a5859b453923bca66f5fb6cea79df7 runtime-root set стал 3 адреса, но test_full_closure_boot_policy.py ещё ожидал прежнюю пару, а workflow summary печатал 2/2.
- Test expectation исправлен commit 1748729886750d6c376e7ef5eb03dfb8576088b2; workflow summary исправлен commit b534391f285729f0b12158f56ba73e3c33c3fb0f.
- На HEAD b534391f285729f0b12158f56ba73e3c33c3fb0f Full Closure job прошёл EH3 metadata audit, EH3 seed manifest, CRT seed manifest, shared-epilog aliases и Full Closure boot-policy gate; точный CFG catalog rebuild выполняется. Новый Xenia результат на этой ревизии ещё не получен.

### Граница подтверждений

- Не менялись исходные карты, миссии, кампании, GM1/TGX, текстовые ресурсы, аудио и source archive corpus.
- Runtime root 0x00550E66 — это доказанное включение функции в closure, а не доказательство завершённой игры.
- WinMain → полноценный игровой цикл, реальный первый игровой кадр с оригинальной логикой/рендером, игровой контроллер, звук, сохранения, продолжительная стабильность и физический запуск на FreeBoot/RGH/JTAG остаются отдельными незакрытыми критериями.
- Никакая сборка не обозначается как 100% playable до прохождения этих критериев. Physical Xbox 360 test device в текущей сессии не подключён.


---

## REV.14 — Исполнение CRT C++ initializer table и следующий closure root (2026-12-09)

### Результат Full Closure run #598

- Run 48344488822, commit b534391f285729f0b12158f56ba73e3c33c3fb0f: точная PE32 CFG-подготовка, 18 shared-block aliases, статически доказанные indirect-call targets, аудит 70-slot dispatch table, fail-closed direct-call lift, zero-TODO проверки, host object compile, Xenon/PPC compile, XSDK build и isolated guest XEX link завершились PASS.
- Xenia запустила оригинальный PE32 guest и дошла до исполнения C++ initializer loop в функции 0x005381C7. Первый вызов 0x00550E66 завершился нормально; следующий слот 0x00552324 содержал target 0x00550E88, который остановил dispatcher: exception 0xE0000003.
- 0x00550E88 — точный CFG function start, 22 байта / 6 инструкций; байты b998156401e8c81dfeff688e175500e80635feff59c3. Отдельных direct incoming branch нет: вызов идёт из подтверждённого косвенного цикла CRT initializer table.
- TLS/FLS namespaces, PTD, heap, static critical sections и CRT lock диагностика в том же Xenia run оставались валидными; проверка TLS/FLS gate стала fail только потому, что guest остановился после найденного dispatch target.

### Исправленная модель CRT initializer roots в текущем main

- Commit d9a0a0daeae30224dff90746ddf7ed84e1a56dd5 добавил независимую проверку PE `.CRT` initializer table: начало 0x0055231C, первый callable slot 0x00552320, конец exclusive 0x00552728, 259 DWORD slots (первый — null), 258 уникальных callable targets.
- Таблица фиксируется по SHA-256 исходных PE-байтов: f3855469de7f8df92253aad86c6e5c21b215b4f2bac70921ec0ad3c4f06fb03c. Каждый target обязан существовать как CFG `start` в executable `.text`, иметь положительный размер и совпадающие entry bytes; call-loop opcode bytes также сверяются с оригинальным PE.
- 0x00550E66 и 0x00550E88 теперь относятся к полной таблице из 258 CRT C++ initializer roots, а не к списку двух delay-load dispatch roots. Commit 2ad5bd276a1b10521504cabeaab9d0ea3e3a4e9c убрал 0x00550E66 из delay-load root list и закрепил это разделение тестом. Это заменяет упрощённую классификацию в REV.13.
- Дополнительно commit f4610539e83ea5ea08204c88b9c50930324c5aa3 исправил нормализацию PE section name при аудите `.text`; актуальный скрипт сравнивает байты и диапазоны функции до добавления корней.
- Full Closure run на актуальном commit 2ad5bd276a1b10521504cabeaab9d0ea3e3a4e9c поставлен в очередь/запущен отдельно; Xenia результат для полного 258-root table ещё не получен.

### Что не менялось и что ещё не доказано

- Исходные MAP, миссии, кампании, GM1/TGX, текстовые ресурсы, звук и архивы оригинальной игры не менялись.
- Успешная компиляция и линковка полного PE32 closure подтверждена, но запуск guest пока не прошёл весь initializer table. Полноценный игровой цикл, первая игровая миссия, игровой ввод, игровой звук, сохранения/загрузка, длительный soak и физическая проверка FreeBoot/RGH/JTAG остаются незакрытыми.
- Стандартный diagnostic XEX и 14-секундный Xenia survival smoke не считаются подтверждением играбельности. Физическая Xbox 360 в этой сессии не подключена.
