# Guest x86 call stack and minimal Win32 HLE

**Date:** 2026-12-05  
**Scope:** bounded 32-bit x86 stack/call semantics and two Kernel32 HLE entry points. This is a guest-runtime integration test, not a full Windows compatibility layer.

## Implemented

- `stronghold_x86_push32` and `stronghold_x86_pop32` read/write the guest stack through `StrongholdGuestMemory`; ESP changes only after the memory operation succeeds.
- `stronghold_x86_call32` pushes the guest return EIP and transfers EIP to the guest target.
- `stronghold_x86_ret32` pops the guest return EIP and supports the immediate stack cleanup used by x86 `RET n`.
- `stronghold_recomp_step` dispatches the generated C function registered for the current guest EIP.
- The guest CPU context has an explicitly host-only `host_context` pointer for HLE service state. Guest pointers and ESP remain 32-bit guest virtual addresses.
- A minimal Kernel32 HLE context implements `GetLastError` and stdcall `SetLastError`; invalid stack/context access records `STATUS_ACCESS_VIOLATION`.
- The Win32 import table resolves exact module/name or module/ordinal pairs to guest stub VAs, and the dispatch table binds those stubs to HLE functions.

## End-to-end regression

The synthetic test verifies:
1. import symbol resolution to HLE stub VAs;
2. dispatch by guest EIP;
3. GetLastError return value in EAX and guest return-address restoration;
4. SetLastError stack argument handling and stdcall cleanup;
5. deterministic access-violation reporting for a missing HLE context.

Additional isolated tests cover push/pop/call/ret stack boundaries and failure atomicity.

## Validation

Native asset/TGX CI run `47517250927` passed on branch head `93226c1fc8de9195e85ef8589cd85e8f47304daa`. Its log reports:
- `recomp_cpu: PASS`
- `recomp_call: PASS`
- `win32_hle: PASS`
- `PASS: bounded PE32/i386 image map and import inventory`

## Limits

Only two Kernel32 APIs are implemented. This does not yet provide file, memory, process, thread, synchronization, windowing, registry, DirectDraw, DirectSound, Miles, Bink, COM, or exception APIs. The guest call stack and HLE stubs are infrastructure only; no lifted Stronghold function or real HD executable has run through them.
