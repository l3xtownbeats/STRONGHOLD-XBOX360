# Current status — Mission 1 boot-path test (2026-12-06)

## Verified code scope

- Normal native XEX boot selects exactly `game:/data/maps/mission1.map`; it does not select the first file returned by directory enumeration.
- Source evidence in the original PE32 executable: map path pointer table at VA `0x0061BC70`, entry 1 → `0x0055A0F0` → `mission1.map`; resolver `0x0049F770`; caller `0x004A94DA` initializes map-index global `0x0129CFC8` to 1 when the value is non-positive before resolving the path.
- The runtime obtains Military Campaign mission 1 briefing text using `game/campaign_text.c` (`sh.tex`, mission 1, BRIEF record) and reports `RU_CAMPAIGN_M1_BRIEF` in the guest log.
- The XEX decodes the selected MAP preview and attempts the 200×200 diamond preview mesh.

## Hard acceptance boundary

This is **not** a playable first mission. The current XEX does not dispatch the original PC PE32 entrypoint or simulation. Actual terrain/GM1 rendering, map-object runtime, campaign state/triggers/objectives, unit AI, economy, construction, combat, victory/defeat, save/load, and physical Freeboot/RGH acceptance are still open. CI host tests, static analysis, R101 and XEX2 build do not close these gameplay or hardware gates. No original game data are included in the public CI package.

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


## R2.30 — HD file-read and seek wrappers (2026-12-06)

- Added experimental guest lifts for exact PE32 addresses 0x00535F06 (handle-serialized read wrapper), 0x005425D3 (HD handle-table lookup), and 0x005428A0 (SetFilePointer wrapper).
- 0x005428A0 calls the resolved guest KERNEL32!SetFilePointer IAT at 0x00552118; the host regression verifies signed relative seek, a high DWORD at 4 GiB, invalid move method, EDX:EAX, and clearing the entry seek flag.
- 0x00535F06 is tested using an explicit synthetic callee at 0x00535945. This proves only wrapper ABI/locking/error contract; the real inner reader 0x00535945 remains unlifted and the wrapper fails closed if it is not registered.
- Exact-head CI: run 47578330692, Host/asset regression SUCCESS on c645a81bf1a61efb0b81a350fc04a6e248003034.
- These lifts remain excluded from the production XEX target. No original PE entry execution, game-playability, native 1080p rendering, 60 FPS, Xenia execution or physical console launch is claimed. See docs/R2_30_FILE_READ_SEEK_WRAPPER_LIFTS_2026-12-06.md for exact boundaries and next gate.


## 2026-12-06 — Stream reader API cross-reference and lazy-import HLE

Original input: `Stronghold.exe`, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`, 2,787,616 bytes, PE32/i386, ImageBase `0x00400000`, SizeOfImage `0x012AB000`, entry `0x005394D4`.

Function `0x00535945` (1,473 bytes; 136 basic blocks; 515 instructions) has had its indirect Win32 calls cross-referenced against the original PE import table and delay-import thunks:

- `0x00535B40`, `0x00535BF8`, `0x00535E24` → `KERNEL32!ReadFile`, IAT VA `0x0055216C`.
- `0x00535C02`, `0x00535D49`, `0x00535E2E`, `0x00535ECA` → `KERNEL32!GetLastError`, IAT VA `0x00552080`.
- `0x00535D3C` → delay-loaded `KERNEL32!MultiByteToWideChar`, guest function-pointer slot `0x0063FE08`, initial resolver thunk `0x00531201`. Its embedded strings are `kernel32.dll` and `MultiByteToWideChar`.

The HLE registry already contains the file APIs used by this routine. A new CP_UTF8 `MultiByteToWideChar` HLE handler is registered, with UTF-16 output, size-query mode, strict-invalid-sequence error 1113, insufficient-buffer error 122, and stdcall stack cleanup. Host regression cases cover these behaviors.

The runtime now contains a byte-verified exact-image lazy-import patcher. It checks the original PE identity, embedded module/procedure strings, resolver-stub instruction pattern, and resolver call target before replacing the `MultiByteToWideChar` and `SetWindowLongA` pointer slots with registered HLE dispatch addresses. The USER32 resolver's module-handle global was corrected to `0x016420B4` from the actual instruction bytes.

**Remaining blockers — this is not a completed lift or release:**

1. Other callsites use the same `MultiByteToWideChar` slot with CP1251/ACP and flags 1/9. The current HLE implementation is CP_UTF8-only and must be extended before those paths are covered.
2. `WideCharToMultiByte` is another lazy import at slot `0x0063FE0C` (resolver thunk `0x005311DC`) and is not yet implemented/patched.
3. Additional lazy imports include `CreateFileW`, `GetCPInfo`, `GetLocaleInfoW`, `GetStringTypeW`, `IsValidCodePage`, `LCMapStringW`, and others. The guest resolver parses PE export directories, whereas current built-in HLE module handles are opaque synthetic values; unpatched lazy imports remain a runtime compatibility risk.
4. Function `0x00535945` still needs a complete generated/reviewed x86→PPC lift and differential tests against original x86 behavior. No fake-success lift has been added.
5. The production XEX bootstrap is still deliberately dormant. Linking PE32/recompiler/HLE objects does not yet execute the original campaign entry point. Xenia exact-XEX and physical Xbox 360 verification remain open.

## 2026-12-08 — exact XEX2 runtime evidence (commit db4256c25d50ce63defd839c2efcbd65951edecc)

### Exact production-candidate XEX in Xenia Canary

- Artifact: `StrongholdHD.xex`, XEX2, 811,008 bytes.
- SHA-256: `cb8d68ea14dbb8525908b191aa9a51058dd02485cb2939e752eb592e6885653e`.
- Pinned Xenia Canary revision: `60622f4`.
- The exact-XEX verifier accepted the image, matched the Gate-A hash, and observed guest markers `TITLE_START` and `CRASH_HANDLER_REGISTERED_XAM_7D4`.
- The exact-XEX report explicitly sets `gameplay_claim: false`. Its Xenia process was stopped by the workflow timeout (exit status 124) after the title-start marker; this is evidence of XEX entry/title startup, not evidence of playable gameplay or a clean natural exit.

### Separate offscreen diagnostic profile — not a game benchmark

- The 18-window offscreen profile ran a different image, `StrongholdXeniaProfile.xex`, SHA-256 `810e4084895f022986b1ef9fd6fbedbfd38190240e78ad3314674303f19ff21e`, using a generated 64x64 checkerboard fixture.
- Its reported frame rates (approximately 1.33–1.63 million frames/s) are synthetic offscreen diagnostic-loop throughput. They are not game FPS, not a 60-FPS gameplay result, and not a 1080p output test.
- The diagnostic log records `MISSION1_MAP_ROUTE=UNAVAILABLE`, missing game data and core folders, `RU_TEX_RUNTIME=UNAVAILABLE`, `RU_MLB_RUNTIME=UNAVAILABLE`, and `GPU_FENCE_TIMEOUT_AFTER_WINDOWS` after 18 windows. The profile report is labelled `DIAGNOSTIC_PASS` with `acceptance_scope=diagnostic_only_gpu_fence_pending`.

### Release consequence

The Fast Track Xenia job completed successfully as a startup/diagnostic gate, but it does not close gameplay gates. The release-lock job reports only 1 of 11 ledger positions closed and `release_authorized=false`. The current XEX2 ZIP remains a CI staging package, not v1.0 and not a complete playable game. Original game assets are not bundled. Physical FreeBoot/RGH/JTAG console launch, Aurora operation, controller-driven gameplay, localization runtime, campaign systems, saves, and soak testing remain unverified.


## 2026-12-08 — fresh Fast Track / Xenia / release-lock audit

Commit evaluated: `6d7cd38e0a717c2125a4690f869904dbd8ad4a99`.
Fast Track run: [48033618282](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48033618282) — completed successfully.

### Verified in this run

- Host regression suite, static analysis, source-level R101 console-safety scan, pinned XSDK/SDL-xenon build, XEX2 inspection, public-source archive exclusion and packaging checks all passed.
- `StrongholdHD.xex`: XEX2, 811,008 bytes, SHA-256 `cb8d68ea14dbb8525908b191aa9a51058dd02485cb2939e752eb592e6885653e`; XEX2 inspection reports Title ID `0x53545250`, 2 libraries and 3 sections.
- Xenia exact-XEX canary accepted the exact Gate-A hash and observed guest `TITLE_START` plus crash-handler registration. The emulator process ended with status 124 under the workflow timeout; this is startup evidence only, not a clean-exit or gameplay pass.
- The separate Xenia performance profile is diagnostic-only: 17 offscreen windows using a generated 64×64 checkerboard. It ended with a GPU fence timeout. Its synthetic frame-rate numbers are not game FPS and do not establish 720p/60 gameplay.
- Release staging reconstructed and hash-checked the legal XEX2-only package. The staging ZIP is 352,357 bytes, SHA-256 `554fb5f31989d629d265eb4fb2d8c53418e22663266c11042c848231d7aa6c8c`. This remains a CI staging artifact, not a public v1.0 release.

### Release lock remains closed

The authoritative ledger reported **1/11 gates closed**, `release_authorized=false`; final milestone execution and v1.0 publication were skipped. The ledger still has G2–G10 pending and M-GOD pending. Its explicit blockers include private/source-locked GM1 and real MAP evidence, paired terrain-editor evidence, full systems acceptance, physical Freeboot/RGH/JTAG first-boot and Aurora/XeXMenu/controller/dashboard-return tests, 1080p evidence, eight-hour soak, and hashed console logs/screenshots. No real GOD sample is source-locked, so no GOD package may be fabricated.

### Runtime integration boundary

The production title currently loads the Mission 1 MAP preview and attempts the bounded MAP-world loader, but the Xenia guest log for this run reports `game:/data/maps/mission1.map` unavailable and `assets: data=missing core-folders=0/6`. The same log reports `stronghold.mlb` and `sh.tex` missing, Russian runtime records `0`, and `RTS_SIMULATION=NOT_ATTACHED`. The V6 controller router updates camera/focus preview state, but it does not dispatch into a live Stronghold building/unit host. The native RTS transaction and gameplay bridge modules remain groundwork until authenticated game data and real engine callbacks are connected.

**Decision:** retain the current XEX2 as a preliminary diagnostic/staging build only. Do not label it a complete playable port, do not claim real game FPS, and do not publish v1.0 until the fail-closed milestone runner accepts commit-bound evidence and the physical-console gates pass.


## REV. — exact Stronghold HD PE32 source intake and first verified lift (2026-12-08)

Source Intake workflow run `48052278703` completed successfully at commit `819b5b21d0557d8ec55dc9672e96765606488689`.

### Immutable input identity

- HD archive from `main/ARHIVE`: 23 RAR5 volumes, 561,339,346 stored bytes; archive tested and extracted successfully.
- Video archive from `main/ARHIVE`: 21 RAR5 volumes, 509,536,128 stored bytes; archive tested and extracted successfully; 174 extracted files, 520,665,295 unpacked bytes.
- Exact `Stronghold.exe`: 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- Exact `sh.tex`: 201,000 bytes, SHA-256 `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`.
- Source identity artifact records the upstream Library archive as 132,672,590 bytes, SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`.
- No original source payloads were uploaded to the workflow artifact or added to the public repository.

### PE32 inventory and function recovery

- Pinned `pcrecomp` revision: `904ac3129d0c9d05efbeec19a1dce6abbe7f5d26`.
- PE32 inventory: 185 imports; exact executable identity check PASS.
- Recovery catalog: 7,434 function records; 8 thunks; 1,984 leaf records; 2,059,552 recovered instruction bytes; 1,330,779 covered bytes of 1,380,352 code bytes (96.41% byte coverage). Full CFG recovery is explicitly false.
- Verified conservative leaf filter produced 162 functions. Generated C batch syntax compilation PASS; host smoke execution PASS.
- Smoke assertions cover register return, partial-register preservation, bounded guest-memory read, EFLAGS behavior, and RET stack cleanup (including RET 4 and RET 8).
- First exact-source lift at VA `0x0045A3D0`, 3 bytes: `mov eax, ecx; ret`. This is a leaf-function proof and ABI smoke test, not a game subsystem port.

### Engineering boundary

This closes the exact executable intake and demonstrates a repeatable, narrowly verified x86-to-C lifting path. It does **not** establish complete control-flow recovery, broad Win32 HLE coverage, game-loop integration, rendering, RTS simulation, campaign execution, save/load, or playable console operation. The lifted batch was compiled and host-smoke-tested; it has not yet been integrated into the Xbox 360 title runtime. No proprietary executable or video payload is committed.

Artifact: Source Intake run `48052278703`, artifact `16163424889` (identity, PE32 inventory, function catalog and smoke metadata only).
