# Stronghold HD 1.11 — register-indirect CALL provenance audit

Date: 2026-12-06  
Source PE32 SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
PCRecomp catalog run: `47607603461`  
Catalog artifact ZIP SHA-256: `9194afb7aabcf8f528e0b697c016370d549bb998de12e9d666ccc59e2e7e90dd`  
`functions.json` SHA-256: `f22ef55f1ddf18ea89ae1af27a86e0c74f7a2827b4886e71b07743e1f92d5afa`

## Scope and method
Deduplicated register-indirect `CALL reg` instructions by guest instruction VA, then inspected up to eight preceding instructions in the same basic block for the nearest local write to the call register. No inter-block reaching-definitions, full register SSA, object-layout recovery, or runtime validation was performed.

## Result
**509 unique register-indirect CALL sites.** A nearest local definition was found for 257 sites; 252 have no local definition in the inspected window.

| Local provenance class | Sites | Interpretation |
|---|---:|---|
| Base+offset memory load | 125 | Object-field / vtable / callback-table candidates; not proven vtables |
| Absolute memory load | 68 | Global function-pointer or dispatch-state candidates |
| Indexed memory load | 16 | Function-table candidates at seven distinct bases |
| Register copy | 48 | Requires wider reaching-definitions analysis |
| No local definition in 8-instruction window | 252 | Requires predecessor/argument/object data-flow |
| **Total** | **509** | |

## Indexed function-table candidates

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

Seven distinct candidate bases: `0x00566028`, `0x00567080`, `0x0061B4C0`, `0x0061B6FC`, `0x00624F88`, `0x00624FD8`, `0x0062AAF8`. Table extents, index bounds and entries have not been read from the exact PE; no target list is certified.

## Additional evidence
- Caller `0x004084B0` contains repeated target loads through a pointer obtained from `[eax]`, then offsets `+0x64`, `+0x6C`, and `+0x80`. This is a COM-style vtable shape, but exact interface identity and slot semantics remain unverified.
- Other base+offset examples include target loads from `[[esi]]`, `[ecx+0x50]` and `[ecx+8]`; these remain object/vtable candidates.
- Absolute-memory candidates include global addresses such as `0x00552228` and `0x005521CC`; these may be callback/global dispatch slots but are not resolved targets.

## Gate impact
**G1 remains PARTIAL / OPEN.** This pass classifies the 509-site inventory and isolates seven indexed function-table candidate bases. It does not resolve targets, prove vtables, verify jump-table extents, or recover the remaining 3.59% of `.text` bytes. No G1 closure or downstream gate advancement is claimed.

## Next bounded work
1. Read exact source PE bytes from the owner-controlled private asset store; preserve the source SHA-256 above.
2. Dump the seven candidate function-table ranges and validate index domains, bounds, and every target against catalog function starts/thunks/aliases.
3. Recover inter-block reaching definitions for the 125 base+offset and 48 register-copy sites; distinguish vtables from ordinary callback tables.
4. Reconcile the 252 sites without local definitions and the 68 absolute-memory candidates.
5. Separately validate the ten unresolved indexed jump-table bases and remaining `.text` byte gaps before closing G1.

No source executable, proprietary game asset, or raw disassembly payload is included.
