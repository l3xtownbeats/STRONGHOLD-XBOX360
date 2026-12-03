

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
