# Stronghold HD 1.11 — register-indirect CALL provenance audit

Date: 2026-12-06  
Source PE32 SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
PCRecomp catalog run: `47607603461`  
Catalog ZIP SHA-256: `9194afb7aabcf8f528e0b697c016370d549bb998de12e9d666ccc59e2e7e90dd`  
`functions.json` SHA-256: `f22ef55f1ddf18ea89ae1af27a86e0c74f7a2827b4886e71b07743e1f92d5afa`

## Scope and method
509 unique register-indirect `CALL reg` sites were deduplicated by guest instruction VA. Pass 1 inspected up to eight preceding instructions in the same basic block. Pass 2 located each CALL in its owning function extent, clipped CFG blocks to that extent, built predecessor edges from catalog successors, and walked backward to the nearest write to the target register. A `must-def` requires the same unique defining instruction on every modeled predecessor path. This is static catalog analysis; no memory values, full SSA, object layouts, or runtime behavior were recovered.

## Pass 1 — bounded local provenance

| Local provenance class | Sites |
|---|---:|
| Base+offset memory load | 125 |
| Absolute memory load | 68 |
| Indexed memory load | 16 |
| Register copy | 48 |
| No local definition in eight-instruction window | 252 |
| **Total** | **509** |

## Pass 2 — intra-function CFG reaching definitions

| CFG result | Sites | Meaning |
|---|---:|---|
| Unique must-definition | 360 | Same defining instruction reaches the CALL on every modeled path |
| Partial path | 138 | At least one path reaches a definition, but another path is missing/cyclic |
| Multiple definitions | 4 | Different definitions reach on different paths |
| No reaching definition | 3 | No producer found in the modeled CFG |
| No owner function | 2 | CALL VA does not map to a catalog start extent |
| CALL absent from owner CFG | 2 | Owner extent exists but CFG does not contain the CALL |
| **Total** | **509** | |

The 360 unique must-definitions:

| Reaching-definition instruction | Sites | Interpretation |
|---|---:|---|
| Absolute-memory load | 174 | Global pointer/dispatch candidates |
| Base+offset memory load | 145 | Object/vtable/callback candidates; not proven vtables |
| Indexed-memory load | 16 | Function-table candidates |
| Register copy | 2 | Requires recursive producer tracing |
| Prior CALL producing EAX | 23 | Return value reaches the CALL, but its semantics/target are unknown |
| **Total** | **360** | |

This establishes 103 additional must-def sites beyond the first local scan. It does not certify target addresses.

## Indexed function-table candidates

Sixteen sites load the call target from indexed 32-bit entries at seven distinct candidate bases:

| Function extent owner | CALL VA | Target load |
|---|---:|---|
| `0x00406B00` | `0x00406FC6` | `edx <- [ecx*4 + 0x00566028]` |
| `0x004070D0` | `0x004071AF` | `edx <- [ecx*4 + 0x00566028]` |
| `0x004071D0` | `0x004072B4` | `eax <- [edx*4 + 0x00566028]` |
| `0x00407B50` | `0x00408124` | `edx <- [ecx*4 + 0x00566028]` |
| `0x0041D400` | `0x0041D5F8` | `ecx <- [eax*4 + 0x00567080]` |
| `0x0046CB00` | `0x0046CB97` | `ecx <- [eax*4 + 0x0061B4C0]` |
| `0x0046CC20` | `0x0046CD4C` | `eax <- [edx*4 + 0x0061B4C0]` |
| `0x0046CC20` | `0x0046CE1A` | `ecx <- [eax*4 + 0x0061B4C0]` |
| `0x00474550` | `0x00474629` | `edx <- [ecx*4 + 0x0061B4C0]` |
| `0x00474550` | `0x00474702` | `eax <- [edx*4 + 0x0061B4C0]` |
| `0x00474720` | `0x004747B8` | `eax <- [edx*4 + 0x0061B4C0]` |
| `0x0048BDD0` | `0x0048BE0F` | `ecx <- [eax*4 + 0x0061B6FC]` |
| `0x004B7280` | `0x004B754F` | `edx <- [ecx*4 + 0x00624F88]` |
| `0x004B76B0` | `0x004B777C` | `ecx <- [eax*4 + 0x00624FD8]` |
| `0x004B99D0` | `0x004B9BEB` | `eax <- [edx*4 + 0x00624F88]` |
| `0x0052F5F0` | `0x0053008B` | `eax <- [edx*4 + 0x0062AAF8]` |

Candidate bases: `0x00566028`, `0x00567080`, `0x0061B4C0`, `0x0061B6FC`, `0x00624F88`, `0x00624FD8`, `0x0062AAF8`. Exact table extents, bounds and contents were not read from the PE; no target list is certified.

## Additional evidence
Caller `0x004084B0` contains repeated target loads through a pointer obtained from `[eax]`, then offsets `+0x64`, `+0x6C`, and `+0x80`. This is a COM-style vtable shape, but exact interface identity and slot semantics remain unverified. Other base+offset and absolute-memory sources remain object/callback candidates.

## Gate impact
**G1 remains PARTIAL / OPEN.** 360 sites have one must-reaching definition in the modeled function CFG, but actual targets, memory contents, vtable identity, and 138 partial-path sites remain unresolved. The ten unresolved indexed jump-table bases and 3.59% remaining `.text` byte gap also remain open. No downstream gate is advanced.

## Next bounded work
1. Read exact source PE bytes from the owner-controlled private asset store; preserve the source SHA above.
2. Dump seven candidate function-table ranges and validate index domains, bounds, and every entry against catalog starts/thunks/aliases.
3. Extend reaching-definitions and producer tracing for the 138 partial-path sites, 4 multi-def sites, 3 no-def sites and 2 register copies.
4. Distinguish the 145 base+offset candidates as actual vtables, callbacks, or ordinary object fields; resolve the 174 absolute-memory candidates and 23 call-return producers.
5. Verify the ten unresolved indexed jump-table bases and remaining `.text` byte gaps before closing G1.

No source executable, proprietary game asset, or raw disassembly payload is included.
