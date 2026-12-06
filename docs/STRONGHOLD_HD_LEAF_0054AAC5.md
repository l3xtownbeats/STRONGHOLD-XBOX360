# Stronghold HD integer leaf experiment — 0x0054AAC5

**Input executable:** `Stronghold.exe`  
**Size:** 2,787,616 bytes  
**SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Guest VA:** `0x0054AAC5`  
**Extent reviewed:** 53 bytes (through `0x0054AAF9`)

## Boundary and instruction profile

The candidate is reached by a direct CALL from `0x00548894`. Its inspected listing is a compact frame-based UTF-16 bounded-compare routine. It contains integer loads/stores, 16/32-bit comparisons, INC/DEC, conditional/unconditional branches, and a plain RET. There are no internal CALLs, indirect transfers, x87, SSE, or MMX instructions in the reviewed extent.

The initial argument layout at entry ESP is:

| Guest address | Meaning |
|---|---|
| `[ESP+0]` | return VA |
| `[ESP+4]` | first UTF-16 pointer |
| `[ESP+8]` | second UTF-16 pointer |
| `[ESP+12]` | mutable comparison limit |

The routine decrements the caller's limit slot on each loop pass, compares UTF-16 code units, advances both pointers by two bytes after equal non-NUL units, and returns the final zero-extended code-unit difference in EAX. With an initially zero limit it returns zero through the early path. The original function uses `ret` without argument cleanup.

## Verification method

`stronghold_hd_leaf_0054AAC5.c` is an explicit manual translation of the reviewed objdump instructions. It routes all guest memory accesses through the bounded `StrongholdGuestMemory` accessors; it does not cast guest VAs to host pointers and is not linked into the production Xbox title.

The host regression covers zero limit, equal strings, first and later mismatch, NUL termination, non-ASCII UTF-16 code units, caller-visible count mutation, stack/return restoration, and an out-of-range guest read. The fixture is a translation test, **not** a pcrecomp-generated function, a full function catalogue, or a differential comparison against a complete x86 CPU emulator. Those gates remain open before adding generated game code to the runtime.

## Reproduction

The Fast Track host Gate-A job builds and runs this fixture with the project's guest-memory, CPU-state, and call/return modules. The production CMake target intentionally excludes the experimental x86 PE/recompiler/HLE modules and this leaf fixture.
