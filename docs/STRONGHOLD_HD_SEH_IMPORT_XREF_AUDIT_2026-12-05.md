# Stronghold HD — RaiseException / RtlUnwind IAT xref audit

**Date:** 2026-12-05  
**Input:** Stronghold.exe extracted from the supplied Stronghold HD archive  
**Bytes:** 2,787,616  
**SHA-256:** 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0  
**ImageBase:** 0x00400000  
**Method:** GNU objdump -p + objdump -d -Mintel; exact IAT VA matching

## Exact static references

| Import | IAT RVA | IAT VA | IAT refs | Direct calls to import thunk |
|---|---:|---:|---:|---:|
| KERNEL32!RaiseException | 0x0015211C | 0x0055211C | 2 CALL | 0 |
| KERNEL32!RtlUnwind | 0x00152114 | 0x00552114 | 1 JMP thunk | 3 |

### RaiseException
- IAT call instruction at 0x00537031.
- IAT call instruction at 0x0054CB5A.

The callsite at 0x00537031 is reached via helper 0x00536FF1. Its argument construction includes exception code 0xE06D7363, noncontinuable flags 1, and three exception parameters; the nearby static constant 0x19930520 is consistent with the MSVC C++ exception magic value. This is a callsite-specific static observation, not proof that every exception follows this form.

The callsite at 0x0054CB5A is in a separate FPU/exception path. It passes a runtime exception code and a parameter-count value; no single fixed exception code is inferred for this path.

### RtlUnwind
The IAT is reached through a tail-jump thunk at 0x0054E296. Three direct CALL instructions target that thunk:
- 0x005371F5
- 0x00541046
- 0x00549C5B

The target-frame, target-IP, exception-record and return-value arguments were independently read from the x86 stack setup at those callsites. This document does not turn those observed values into a general handler implementation.

## SEH evidence and limits
The locked HD .text disassembly contains 127 instructions referencing FS:[0]. This is a static instruction count, not a count of distinct registration frames, handlers, or runtime raises. The executable also contains registration code that reads and updates the previous FS:[0] link and several local handler entrypoints. A complete SEH implementation must model the guest TIB/FS base, registration chain, exception record/context, search phase, unwind phase, nested frames and handler execution.

The Win32 RtlUnwind contract defines the target frame, target instruction pointer, optional exception record and return value inputs. The Windows exception record carries the exception code, flags, nested record, faulting address, parameter count and exception information. The static xref audit is not a substitute for those runtime semantics.

## Reproducible tool
The audit is implemented by:
- tools/tests/stronghold_hd_import_xref.py
- tools/tests/test_stronghold_hd_import_xref.py

Run against the original extracted file:
python3 tools/tests/stronghold_hd_import_xref.py /path/to/Stronghold.exe --output build/stronghold_hd_seh_iat_xrefs.json

The tool verifies the exact locked executable SHA-256 before invoking GNU objdump. Synthetic tests cover import-table parsing, IAT references, direct thunk callers, missing imports, missing xrefs and hash enforcement. The report JSON committed alongside this document records the exact run on the private source file; the proprietary executable is not committed.

## Implementation decision
No KERNEL32!RaiseException or KERNEL32!RtlUnwind handler is added in this package. The current runtime CPU has an fs_base field, but runtime attach does not yet establish a guest TIB/FS:[0] registration chain or dispatch the verified guest handlers. A success-return stub would falsely claim SEH support and is rejected. The next dependency is W03: guest SEH/TIB model and handler search/unwind with nested-frame regression tests.
