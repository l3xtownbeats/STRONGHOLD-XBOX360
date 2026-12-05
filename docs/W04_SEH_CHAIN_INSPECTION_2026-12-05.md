# W04 — Stronghold HD x86 SEH registration-chain inspection

**Date:** 2026-12-05  
**Branch:** `integration/gamepad-native-v6`  
**Verified HEAD:** `3133f93dca0b9512816410c6e7b82e47214d8dd6`  
**Source executable:** `Stronghold.exe`, 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Host CI:** asset-stage run [47559470899](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47559470899) — SUCCESS

## Static evidence from the locked executable

The disassembly was regenerated from the exact executable hash above with GNU objdump 2.44, PE32/i386 Intel syntax. The relevant instructions establish the first two fields of the standard x86 registration record.

### Registration site at 0x00540F14

The prologue emits:

- `0x00540F28: push 0x00540FA4` — stores the handler address.
- `0x00540F2D: push DWORD PTR fs:0` — stores the previous chain head.
- `0x00540F3F: mov DWORD PTR fs:0, esp` — installs the new record.

The resulting record begins with `Next` at offset `+0` and `Handler` at offset `+4`. The handler at `0x00540FA4` accesses additional record and scope metadata; the current walker intentionally does not interpret it.

### Registration site at 0x00549CAD

The prologue emits:

- `0x00549CB8: push 0x00549C68` — handler address.
- `0x00549CBD: push DWORD PTR fs:0` — previous chain head.
- `0x00549CD0: mov DWORD PTR fs:0, eax` — installs a pointer to the record.

The surrounding frame also carries `-2` and saved/cookie data after the first two fields. The common handler at `0x00549C68` is separate from the generic two-DWORD registration prefix.

These are stack-allocated records. Since x86 stacks grow downward, a newer record is at a lower guest address and its `Next` link points toward an older frame at a higher address. The walker checks that monotonic direction as a corruption guard. It does not assume the rest of the MSVC scope-table record format.

### Exception imports

The separate import cross-reference audit records:

- `RaiseException`: IAT VA `0x0055211C`, direct call sites `0x00537031` and `0x0054CB5A`.
- `RtlUnwind`: IAT VA `0x00552114`, thunk `0x0054E296`, direct call sites `0x005371F5`, `0x00541046`, and `0x00549C5B`.

At `0x005371D9` the executable reads `FS:[0]`, stores the prior chain head, and calls the RtlUnwind thunk at `0x005371F5`; it then restores a chain link at `0x00537215`. This is evidence of active guest unwind usage, not permission to stub the import.

## Implemented read-only walker

Files:

- `xbox360/win32_seh.h`
- `xbox360/win32_seh.c`
- `xbox360/tests/test_win32_seh.c`

`stronghold_win32_seh_walk_registration_chain` reads the TIB head through the bounded FS-relative guest-memory accessor, validates each complete 8-byte record, and copies an ordered snapshot only after the entire chain has passed validation.

Checks include:

- null/invalid arguments and uninitialized FS base;
- 4-byte record alignment and the complete two-DWORD record within guest memory;
- mapped handler addresses;
- the `0xFFFFFFFF` end-of-chain sentinel;
- duplicate/self/cyclic links and backward/out-of-order links;
- a hard cap of 128 records;
- caller capacity without partial output writes.

Hostile-input tests exercise an empty chain, two linked records, insufficient output capacity, self-link, backward/cyclic link, unaligned record, unmapped record, unmapped handler, missing FS base, and the 128-record limit.

## Scope boundary — not a complete SEH implementation

This work verifies and inspects the registration-chain prefix. It does **not**:

- construct `EXCEPTION_RECORD` or x86 `CONTEXT` objects;
- invoke any guest handler or implement handler disposition/search;
- parse or execute the observed MSVC scope tables;
- restore nonvolatile registers/stack state during unwind;
- implement `RaiseException` or `RtlUnwind`.

Both imports remain unresolved. This is intentional: a success-return stub would skip real guest control-flow unwinding and corrupt execution.

## Next W05 gates

1. Recover the exact handler ABI and scope-table field meanings from the concrete handler entrypoints and their callers.
2. Validate exception flags, establisher frame, registration record ownership and stack bounds against actual guest instructions.
3. Implement the search phase and unwind phase separately with nested-frame tests.
4. Only then bind the two imports and run a byte-identified PE execution test under Xenia.
