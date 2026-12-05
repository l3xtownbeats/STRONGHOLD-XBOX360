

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

`default.xex` is intentionally copied byte-for-byte from `StrongholdXbox360.xex` as the DashLaunch Default target. This is now documented in the root README. It is not a separate executable variant.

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

- BUILD now runs `cmp build-xbox360/StrongholdXbox360.xex build-xbox360/default.xex` on every successful XEX build.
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
- tools/release/inspect_xex2.py expands the XEX2 image, enumerates PE sections, decodes imported kernel/XAM ordinals against the pinned XSDK catalogue, and rejects unexpected import libraries and debug/devkit imports. JSON inventories for both hello-xenos.xex and StrongholdXbox360.xex are uploaded with the build artifact.
- Fast Track builds and checks hello-xenos.xex **before** building the game XEX. The console-side hello-xenos launch remains a manual first-boot acceptance item; CI does not claim that it booted on a physical Xbox.
- The XEX2 is unsigned by design for FreeBoot/RGH/JTAG. This is expected for the target; no retail signature is claimed.
- Folder-launch checks for Aurora, XeXMenu, and DashLaunch Default are listed in FIRST_BOOT_ACCEPTANCE.md; they are not marked PASS until observed on hardware.

### F-2 / M-GOD — explicitly not available

- M-GOD is added as a separate optional delivery-format milestone in gates.status. Current state: **PENDING**.
- A real, comparable scene GOD sample has not been supplied/audited in the project evidence. The container layout and metadata are therefore not guessed or synthesized.
- M-GOD closure requires the one SSOT TitleID, a sample hash/provenance record, structure and metadata comparison against that real sample, a successful GOD build and console mount, plus extracted inner-XEX cmp=0 against F-1. The machine ledger rejects M-GOD closure without sample/package hashes, xex_cmp=0, mount evidence and a successful CI run.
- Until that evidence exists, no GOD asset is built or attached. The release README's section 2.2 explicitly says GOD is unavailable; only F-1 XEX2 may be used.

### Release archive composition and legal asset boundary

The F-1 archive builder tools/release/package_distribution.sh creates Stronghold360-XEX2-FreeBoot.zip containing only:
- StrongholdXbox360.xex and byte-identical default.xex (cmp=0);
- installation README.md;
- CHANGELOG.md;
- internal SHA256SUMS.txt.

The Release also attaches the two XEX files, the ZIP, CHANGELOG and checksum inventories. The README documents the FreeBoot path Hdd1:\Games\Stronghold360\, requirements, current capabilities and known unimplemented systems, legal asset handling, and the M-GOD condition. No Aurora plugin is included; the project does not own it.

**Excluded from every release archive:** the original game's data\ directory and gm\, gfx\, gfx8\, fx\, maps\, help\, binks\, stronghold.mlb, and sh.tex. Users copy these only from their own legal installation. Ripped/proprietary assets are not added to the release package.

### First-boot acceptance additions

FIRST_BOOT_ACCEPTANCE.md records manual hardware checks:
- hello-xenos.xex is the first XEX to be run before the Stronghold game XEX;
- deployment from Hdd1:\Games\Stronghold360\ must launch;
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


## REV.34 — Controller runtime and renderer-matched preview cursor journal (2026-12-05)

### V7.0–V7.3 implementation record

- V7.0: added the XAM snapshot adapter (xam_pad_adapter.c/.h) using pinned XSDK revision 7ae10f3d8425e2d5088ecf0523ffcb49f3ec565c. XAM button masks are explicitly translated to Stronghold masks; axes and triggers are copied from the verified INPUT_GAMEPAD layout.
- V7.1: added deterministic controller_runtime.c/.h, composing XAM translation, gamepad-state update and contextual command routing. Duplicate/out-of-order simulation frame IDs are rejected before state mutation. The actual game loop must still own the 60 Hz scheduler.
- V7.2: added the 400×400 serialized MAP cursor bridge. It maps valid isometric tile hits to the verified 80,400-entry serialized lattice; it does not validate construction or issue gameplay commands.
- V7.3: added map_preview_cursor.c/.h, an inverse transform for the diagnostic renderer's separate 200×200 preview mesh. It returns a preview pixel index (40,000 possible pixels), not a 400×400 serialized MAP index. The test exhaustively round-trips all 40,000 tile centers at 1280×720 and checks invalid/out-of-viewport inputs.
- Added strict C17 host tests, GCC -fanalyzer, ASan and UBSan coverage for the new adapters/bridges, and added their sources/tests to the relevant CMake and Fast Track sparse-checkout manifests.

### CI run 47511907773 — exact outcome

- SMOKE FIRST — host GM1/MAP fixtures + Aurora packager: SUCCESS.
- GAMEPAD CORE V6 — C17 input and command verification: SUCCESS.
- GATE-A BUILD — host tests then XEX2: FAILURE in tools/tests/test_public_asset_exclusion.py, which flags proprietary archives under ARHIVE/ (Stronghold HD and video multipart RAR files). The log shows preceding MAP, mesh, controller, parser and asset tests passing; the failure is the repository-wide public-asset exclusion policy, not a reported C compilation or controller-test failure.
- G3, GATE-B, PREP-RELEASE, RELEASE-LOCK, Xenia canary and publishers were SKIPPED after GATE-A failed. No release was published and no Xenia or physical-console runtime acceptance is claimed.
- Do not delete, relocate or alter ARHIVE/ to make CI green. Preserve proprietary source archives; correct the policy/asset-source boundary in a separate reviewed change.

### Integration boundary

The new modules are verified geometry/input components, not a complete RTS integration. The current XEX remains a diagnostic renderer. No RS-driven preview cursor draw pass, GPU highlight, original gameplay loop, placement validator, construction commit, army-order commit, or physical Xbox 360 acceptance has been demonstrated. Keep the 200×200 preview coordinate space separate from the 400×400 serialized gameplay MAP space.

Branch: integration/gamepad-comfort-v6; PR #35 remains OPEN and unmerged. main, PR #36, NAND and proprietary archives remain untouched.


## REV.35 — Mandatory incremental engineering journal protocol (2026-12-05)

From this revision onward, every work session and every completed 'Далее' increment must leave a durable checkpoint before reporting completion. The checkpoint is written to this repository branch, not merely retained in chat:

1. Update PORTING_STATUS_XBOX360.md with the exact files/modules changed, implementation scope, tests actually run and outcomes, CI run/job IDs, commit SHA, known failures, integration boundaries, and the next concrete continuation point.
2. Update the relevant subsystem journal (for controller work: xbox360/GAMEPAD_CONTROL_V6.md) with API/behavior changes, test coverage and any constraints needed to resume safely.
3. Commit both journal updates to integration/gamepad-comfort-v6 and verify the resulting branch HEAD and file contents after the write.
4. Never record planned work as completed. Distinguish local/host tests, CI build, Xenia execution and physical-console acceptance. Record failed/skipped gates verbatim with cause.
5. Preserve main, PR #36, ARHIVE proprietary inputs and NAND. Do not merge PR #35 or publish a release without explicit user authorization.
6. End each increment with a concise resume marker: current branch/HEAD, last verified state, blockers and the next action.

This is an in-session checkpoint protocol. It runs whenever work is performed in the conversation; it is not a background agent and cannot write new entries while no work session is active.


## REV.36 — RS-driven diagnostic MAP preview cursor (2026-12-05)

### V7.4 implementation

- Updated xbox360/main.c to retain the exact half-tile extents from StrongholdMapPreviewMeshResult as Q16 pixel values when the 200×200 preview mesh is built.
- The diagnostic renderer initializes a screen-relative focus cursor at viewport center and feeds translated XAM snapshots through StrongholdGamepadState. RS uses the existing 8% radial deadzone and linear response; cursor motion is clamped to the viewport.
- While the MAP preview is active and its mesh is ready, the renderer calls stronghold_map_preview_cursor_to_tile with the exact mesh extents. A green '+' is drawn at the pointer and a diagnostic label displays tile_x, tile_y and preview_pixel_index. No overlay is drawn when the pointer is outside a valid diamond.
- This is a diagnostic renderer integration only. The render loop is vblank-paced and is not asserted to be the original Stronghold 60 Hz simulation. No world camera transform, 400×400 serialized MAP index, placement validator, build commit or army command is involved.

### CI status

- New CI runs were triggered for commits 2b82399b385e6541a6c0f5cee03fe73f78598b73 and 8ed4c32f87196d7c8c31889eead6eb5761fd3477. Run 47516454722 was pending at journal time; run 47516437362 was in progress. Do not mark the new renderer integration as build-verified until the latest run completes and logs are inspected.
- Previous completed Fast Track run 47516344495: GAMEPAD CORE V6 SUCCESS, SMOKE FIRST SUCCESS, GATE-A FAILURE; downstream G3/GATE-B/Xenia/release jobs SKIPPED. The previous failure is the existing public-asset exclusion check flagging proprietary multipart archives under ARHIVE/. Those archives remain untouched.

### Resume point

Inspect run 47516454722 first. If C compilation fails, correct the exact compiler error and rerun. If it passes to the known asset-exclusion failure, inspect Xenos text overlay coordinates/appearance in Xenia before promoting this renderer-only cursor. Then proceed to a proper overlay primitive only if Xenia evidence shows the text marker is inadequate. No physical Xbox 360 test is claimed.


### REV.36 CI addendum — 2026-12-05

- Run 47516454722 on source commit 8ed4c32f87196d7c8c31889eead6eb5761fd3477 completed: GAMEPAD CORE V6 SUCCESS; SMOKE FIRST SUCCESS; GATE-A FAILURE at tools/tests/test_public_asset_exclusion.py because proprietary multipart RAR files in ARHIVE/ are detected. G3, GATE-B, Xenia canary, PREP-RELEASE, RELEASE-LOCK and both publishers were SKIPPED.
- The failing check occurs in the host-test phase before the XEX2 build step. Therefore this run does not establish that the edited main.c compiles into an XEX. No Xenia execution or console test is evidenced.
- The renderer source correction for the mesh guard is present in commit 8ed4c32f; a later workflow run on the journal commit is still being monitored. Do not mark V7.4 build-verified until a job actually reaches and passes the XEX2 build.


## REV.37 — RS-to-preview integration regression and CI contract corrections (2026-12-05)

### V7.5 implementation record

- Added `xbox360/tests/test_map_preview_focus.c`: composes the existing right-stick focus update with the renderer-matched 200×200 inverse projection. It verifies a valid initial tile hit, positive RS-X motion, stable Y, movement to a different preview tile, correct `y*200+x` index, and neutral-stick deadzone stability.
- Added the focus-route test to the dedicated GAMEPAD CORE V6 strict-C17, GCC `-fanalyzer`, and ASan/UBSan steps, and its path to sparse checkout.
- The first full GATE-A host test attempt (run 47517004107, source commit 7d69ad26dbe3a8d0355aa882e5ff4715c1dd56fa) failed at `verify_checkout_manifest.py`: workflow sparse-checkout block 9 included the new test but `paths.yaml` did not. Corrected the SSOT manifest in commit d128c33338487123e8e80832296fdf3c0f79c948.
- Added all controller bridge/runtime/adapter source and test paths to the Fast Track pull_request path filter. The first generated filter entries were malformed; immediately corrected them in commit 830bcd83e54008bf947e191e2b51981e61de7cdb. The resulting YAML entries are normal quoted repository paths.
- Addressed the preview inverse-transform review finding: `map_preview_cursor.c` now accepts any nonzero Q16 half-tile extents rather than rejecting valid extents below one pixel. The renderer mesh permits subpixel half-height values at supported lower resolutions.
- Added a 640×480 subpixel regression to `test_map_preview_cursor.c`, deriving dimensions from the same fit formula as `map_preview_mesh.c` and verifying tile (100,100) and preview index 20100.
- Run 47517166279's GAMEPAD CORE job exposed an obsolete assertion that expected a 0.999-Q16 extent to be rejected. Removed that obsolete assertion in commit cabb5bc079d6386aa8064f9f41c473d637bda524; the new 640×480 positive subpixel test remains.

### CI evidence and limits

- Run 47517004107: GAMEPAD CORE V6 SUCCESS; SMOKE FIRST SUCCESS; GATE-A host tests stopped at sparse-checkout manifest mismatch before XEX build.
- Run 47517166279: GAMEPAD CORE V6 FAILURE only because the old test asserted that a nonzero subpixel extent must be rejected; SMOKE FIRST SUCCESS; GATE-A was still running when inspected. This was a test expectation failure, not a reported production-code failure.
- Run 47517179149 / 47517239738 and later merge-ref runs were queued/in progress at checkpoint time. Do not mark the revised subpixel test or current XEX build as passed until the latest job logs are inspected.
- No XEX2 build, Xenia execution, or physical Xbox 360 acceptance is claimed by this revision. Preserve `ARHIVE/`; do not bypass the public-asset exclusion policy.

### Integration boundary and resume point

The RS route is host-tested as a composed input/geometry adapter only. It still drives the diagnostic renderer, not the original Stronghold gameplay scheduler or placement/selection/order commit path. 200×200 preview indices remain distinct from 400×400 serialized gameplay MAP indices.

Branch: `integration/gamepad-comfort-v6`; current source HEAD at this journal entry: `cabb5bc079d6386aa8064f9f41c473d637bda524`. PR #35 remains OPEN/unmerged. `main`, PR #36, NAND and `ARHIVE/` remain untouched.

Next: inspect the newest Fast Track run after this journal commit; require strict C17, analyzer, ASan/UBSan, and full host suite to pass. If GATE-A advances, verify whether it reaches XEX2 build; separately keep Xenia and physical-console validation open.


### REV.37 CI addendum — run 47517312581 (2026-12-05)

- GAMEPAD CORE V6: SUCCESS, including strict C17, GCC `-fanalyzer`, ASan and UBSan for the composed RS focus route.
- SMOKE FIRST: SUCCESS.
- GATE-A host test step reached `CHECKOUT_MANIFEST_PASS sparse_checkout_blocks=9 paths=55`; MAP/80,400 tile, controller, command, group, camera, queue, unit-selection, rendering and other listed host tests passed. It then failed only at `tools/tests/test_public_asset_exclusion.py`, which reports proprietary multipart RAR files under `ARHIVE/`.
- GATE-A stopped before host static analysis, R101 and XEX2 toolchain/build. Therefore this run does not compile the updated renderer `main.c` into XEX. G3, GATE-B, Xenia canary and release/publisher jobs were skipped.
- Run 47517329178 on subsystem-journal commit 4e583c3520a856772dd712b82cb7a01ea8de59ba completed: GAMEPAD CORE V6 SUCCESS, SMOKE FIRST SUCCESS, GATE-A failed at the same public proprietary-archive exclusion after the host tests. G3, GATE-B, Xenia and release jobs were skipped. This confirms the revised controller/preview host suite on the same source tree.
- No changes to `ARHIVE/`, `main`, PR #36 or NAND. PR #35 remains open and unmerged.
