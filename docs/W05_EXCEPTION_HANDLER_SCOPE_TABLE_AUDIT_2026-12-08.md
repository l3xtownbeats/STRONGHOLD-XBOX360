# W05 — Stronghold HD RaiseException, handler and scope-table audit

**Date:** 2026-12-08  
**Branch:** \`integration/gamepad-native-v6\`  
**Exact input:** \`Stronghold.exe\`, 2,787,616 bytes, SHA-256 \`90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0\`  
**Image base:** \`0x00400000\`; PE32/i386  
**Automated audit:** \`tools/tests/stronghold_hd_seh_semantics.py\`  
**Regression suite:** \`tools/tests/test_stronghold_hd_seh_semantics.py\`

## 1. First software-exception path — 0x00536FF1

The code at \`0x00536FF1\` copies eight DWORDs from the read-only template at \`0x0055C314\` to a local stack array. The exact template is:

| DWORD | Value | Use observed in the caller |
|---:|---:|---|
| 0 | \`0xE06D7363\` | exception code |
| 1 | \`0x00000001\` | exception flags |
| 2 | \`0x00000000\` | unused template field |
| 3 | \`0x00000000\` | unused template field |
| 4 | \`0x00000003\` | number of exception arguments |
| 5 | \`0x19930520\` | first exception argument / compiler metadata marker |
| 6 | \`0x00000000\` | overwritten by original argument 0 |
| 7 | \`0x00000000\` | overwritten by original argument 1 |

The helper then sets local DWORD 6/7 from its two original arguments. If the second original argument is non-null and its first byte has bit \`0x08\` set, the first exception argument is changed from \`0x19930520\` to \`0x01994000\`.

At call site \`0x00537031\`, the stack push order is the standard four-parameter Win32 \`RaiseException\` order:

| Parameter | Value passed |
|---|---|
| \`dwExceptionCode\` | \`0xE06D7363\` |
| \`dwExceptionFlags\` | \`1\` |
| \`nNumberOfArguments\` | \`3\` |
| \`lpArguments\` | pointer to the local array at \`[EBP-0x0C]\` |

Microsoft documents \`RaiseException\` as a software-generated exception API with those four parameters; flag bit 0 means noncontinuable. The exact call shape and array values above are independently observed in the locked PE, not inferred from a generic compiler recipe. See [Microsoft Learn — RaiseException](https://learn.microsoft.com/windows/win32/api/errhandlingapi/nf-errhandlingapi-raiseexception).

## 2. Second, dynamic RaiseException path — 0x0054CB5A

The second call builds its argument list dynamically:

- code: \`[EBP+0x10]\`
- flags: \`0\`
- number of arguments: \`EBX\`
- argument array: \`[EBP+0x08]\`

The import call is a direct IAT call to \`KERNEL32!RaiseException\` at IAT VA \`0x0055211C\`. This is a separate path from the fixed three-argument template at \`0x00537031\`; the two paths must not be collapsed into one hard-coded exception payload.

## 3. Two observed handler families

The locked PE registers two local handler entrypoints and two separate local scope-unwind helpers. Their common visible shape is not sufficient to treat the rest of their registration records as one universal structure.

### Handler A — 0x00540FA4, local scope helper 0x00540F14

The registration prologue at \`0x00540F14\` pushes handler VA \`0x00540FA4\`, pushes the previous \`FS:[0]\` head, and installs the new record at \`FS:[0]\`.

Handler observations:

- reads the first handler argument from \`[ESP+4]\`;
- tests the DWORD at that pointer plus \`0x04\` against mask \`0x06\`;
- the non-cleanup branch leaves EAX = 1;
- the cleanup branch validates a stack cookie, reads a saved frame value at \`[record+0x18]\`, and calls helper \`0x00540F14\`;
- it passes record fields \`+0x0C\`, \`+0x10\`, and \`+0x14\` to that helper;
- after cleanup it writes the helper's state through the pointer at \`[ESP+0x10]\` and returns EAX = 3.

The helper receives scope-info from the record field at +0x14, target-state from +0x10, and a cleanup field from +0x0C. The handler restores EBP from +0x18. Its [ESP+0x10] write targets the fourth standard handler parameter (the dispatcher-context slot), not an undocumented fifth argument. The helper uses this scope-info pointer as follows:

| Scope-info offset | Observed use |
|---:|---|
| \`+0x08\` | scope-table base |
| \`+0x0C\` | current state |
| stack \`+0x34\` | target state |

The table walk scales the state by 12 bytes and adds an additional `0x10` byte base bias. That 16-byte prefix matches the four DWORD EH4 cookie-metadata header fields (`GSCookieOffset`, `GSCookieXOROffset`, `EHCookieOffset`, `EHCookieXOROffset`). The exact table-header contents have not yet been extracted, so this remains an EH4-layout candidate rather than a version claim. Each entry is 12 bytes. The field roles match the public MSVC EH4 scope-record shape `{ EnclosingLevel, FilterFunc, union { HandlerAddress, FinallyFunc } }` documented in the open MSVC CRT source [chandler4.c](https://github.com/ojdkbuild/tools_toolchain_vs2017bt_1416/blob/master/VC/Tools/MSVC/14.16.27023/crt/src/i386/chandler4.c). This is a structural match, not proof that the game used that exact CRT/compiler revision.

| Entry offset | Observed behavior |
|---:|---|
| `+0x00` | `EnclosingLevel` / previous try-state; copied back into current state |
| `+0x04` | `FilterFunc` pointer; nonzero means this is a filter scope, so the termination callback is skipped |
| `+0x08` | union `HandlerAddress` / `FinallyFunc`; invoked as a termination callback when `FilterFunc` is null |

### Handler B — 0x00549C68, local scope helper 0x00549CAD

The prologue at \`0x00549CAD\` registers handler \`0x00549C68\` at \`FS:[0]\` and initializes a current state of \`-2\` in its surrounding frame.

Handler observations:

- reads the first handler argument from \`[ESP+4]\`;
- tests the DWORD at that pointer plus \`0x04\` against mask \`0x06\`;
- the non-cleanup branch leaves EAX = 1;
- the cleanup branch reads a stack value at [ESP+0x14], checks the cookie at context-0x04, restores EBP from context+0x10, and passes context+0x24 (scope-info pointer) and context+0x28 (target state) to helper 0x00549CAD;
- after cleanup it writes state through \`[ESP+0x10]\` and returns EAX = 3.

The handler's `[ESP+0x14]` read is the fifth stack word including the return address, beyond the documented four-parameter x86 `_except_handler4` prototype. Its producer and private-frame meaning remain unresolved; it is not asserted to be a formal fifth API argument. The helper uses the supplied scope-info pointer with the same observed `+0x08` table-pointer and `+0x0C` current-state fields. Its table address is `base + state*12` — unlike Handler A, it does **not** add the `0x10` byte prefix, so this helper appears to receive a pointer already advanced to the record array. Entry offsets \`+0x00\`, \`+0x04\`, and \`+0x08\` perform the same next-state, zero-tested guard, and callback roles.

Both helpers set up their own stack registration record while performing local cleanup. The callbacks are staged through \`0x00549D5D\` and invoked indirectly by \`0x00549D7C\`. The trampoline stores callback/context/frame values in the record it is preparing.

**Important unresolved detail:** Handler A uses [ESP+0x08] as its establisher/record pointer and [ESP+0x10] as the fourth dispatcher-context parameter. Handler B reads [ESP+0x14], beyond the standard four-parameter frame. The producer and meaning of that additional stack slot are unresolved. No fifth formal API argument or generic MSVC handler structure is asserted.

## 4. Handler return dispositions

Both handlers return EAX = 1 on the non-cleanup path and EAX = 3 after cleanup. These values match the x86 `EXCEPTION_DISPOSITION` enumeration: 1 is `ExceptionContinueSearch`; 3 is `ExceptionCollidedUnwind`. The tested flag mask `0x06` is `EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND`. This is consistent with the helpers being invoked during unwind, not a generic success/failure return.

## 5. Three concrete RtlUnwind call sites

The import thunk is at \`0x0054E296\`, tail-jumping through IAT VA \`0x00552114\`. Microsoft documents \`RtlUnwind(TargetFrame, TargetIp, ExceptionRecord, ReturnValue)\`; the three callers push arguments right-to-left as follows. See [Microsoft Learn — RtlUnwind](https://learn.microsoft.com/windows/win32/api/winnt/nf-winnt-rtlunwind).

| Call site | TargetFrame | TargetIp | ExceptionRecord | ReturnValue |
|---|---|---|---|---|
| \`0x005371F5\` | \`[EBP+0x08]\` | \`[EBP-0x08] = 0x005371FA\` | \`[EBP+0x0C]\` | \`0\` |
| \`0x00541046\` | \`ECX\` | \`0x0054104B\` | \`0\` | \`0\` |
| \`0x00549C5B\` | \`[EBP+0x08]\` | \`0x00549C60\` | \`0\` | \`0\` |

At the first call site, post-call code clears exception flag bit 1 and restores the previous \`FS:[0]\` head from the saved frame value. This confirms that the imported unwind function is involved in real guest frame control flow; it cannot safely be implemented as a return-only stub.

## 6. Automated audit and CI

The new audit script:

- rejects any executable whose SHA-256 differs from the locked input;
- parses the PE32 section table itself and reads the \`.rdata\` template by RVA with raw-section bounds checks;
- invokes GNU \`objdump -d -Mintel\`;
- verifies **100 exact instruction addresses** covering both RaiseException paths, both handler/scope-helper families, the callback trampoline and all three RtlUnwind sites;
- emits a JSON evidence report without writing or modifying the executable.

The synthetic regression suite verifies the report contract, rejects a changed exception template, rejects a changed handler/unwind instruction, and tests bounded PE RVA mapping.

Both new scripts are wired into the Native Asset/TGX and Fast Track path filters and test commands. Asset-stage run [47966433016](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47966433016) completed SUCCESS on commit \`f87b83f7d6c6ef1a3d7819f0263b29584e11d89a\`; its log includes execution of \`python3 tools/tests/test_stronghold_hd_seh_semantics.py\`.

## 7. Implementation boundary

This is static reverse-engineering evidence only. It does **not** implement:

- \`RaiseException\` dispatch or frame search;
- \`EXCEPTION_RECORD\` / x86 \`CONTEXT\` construction and guest handler invocation;
- the full registration-record / dispatcher-frame ABI;
- generic interpretation of the two custom scope-table variants;
- unwind state restoration or transfer to a guest continuation IP.

The two imports remain unresolved and fail closed. The next implementation gate is a guest-side handler invocation/search layer with explicit CPU context snapshots, exact registration ownership, nested-frame tests, and then a separate RtlUnwind state-restoration test suite. Only after those pass may either import be bound.

