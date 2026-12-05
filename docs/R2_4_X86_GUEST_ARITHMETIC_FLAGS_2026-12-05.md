# x86 guest arithmetic flags — initial Xenon runtime slice

**Date:** 2026-12-05  
**Scope:** deterministic 32-bit integer flag helpers for the lifted x86 guest CPU context. This is a semantic foundation for generated C, not a complete x86 interpreter.

## Implemented

- Even parity calculation for the low result byte.
- ADD32 result and CF/PF/AF/ZF/SF/OF updates.
- SUB32 result and CF/PF/AF/ZF/SF/OF updates.
- LOGIC32 result flag updates: CF and OF are cleared; PF/ZF/SF are set from the result; AF is preserved because x86 defines it as undefined for logical instructions.
- INC32 and DEC32 update arithmetic flags while preserving CF, matching x86 instruction semantics.
- All helpers preserve unrelated EFLAGS state and force the reserved bit 1.

## Regression vectors

- signed overflow: `0x7fffffff + 1` and `0x80000000 - 1`;
- unsigned carry: `0xffffffff + 1`;
- unsigned borrow: `0 - 1`;
- auxiliary carry and low-byte even parity;
- logic zero-result flags and deterministic AF preservation;
- INC/DEC carry preservation;
- null CPU context returns the arithmetic result without attempting a state write.

## Limits

This does not yet implement shifts/rotates, multiply/divide, condition-code generation for every instruction family, x87/SSE execution, string instructions, segment checks, exceptions, or the full pcrecomp helper ABI. The helpers must be mapped to the pinned lifter's emitted code before any generated Stronghold C is considered executable.

## Next gate

Compare the exact helper operations emitted by the pinned pcrecomp revision against this API. Add only the required instruction semantics, then run differential tests against an independent x86 reference before cross-compiling representative lifted functions with the pinned Xenon toolchain.
