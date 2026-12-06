# W05 — Windows x86 exception-state materialization

**Date:** 2026-12-06  
**Source PE:** `Stronghold.exe`, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Code commit:** `a66bf897d646a32ee7637c3f049584787859e2e8`  
**Gate:** G4 remains OPEN

## Implemented

`stronghold_win32_seh_materialize_exception_state` writes two caller-provided guest-memory objects:

- x86 `EXCEPTION_RECORD`: 80 bytes (`0x50`), with ExceptionCode, ExceptionFlags, nested-record pointer, explicit exception address, parameter count and 15 DWORD information slots.
- x86 `CONTEXT`: 716 bytes (`0x2CC`), with the Windows x86 field order. Register and segment values come from `StrongholdX86CpuState`; EFLAGS is generated through `stronghold_x86_eflags_pack`.

The CONTEXT flags are exactly `0x00010007`: `CONTEXT_i386 | CONTEXT_CONTROL | CONTEXT_INTEGER | CONTEXT_SEGMENTS`. Floating-point/debug/extended register regions are cleared but not advertised. This avoids claiming state that the current virtual CPU cannot fully preserve.

Microsoft ABI references: [32-bit x86 CONTEXT](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-context-r2), [EXCEPTION_RECORD](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-exception_record), and [exception dispatching](https://learn.microsoft.com/en-us/windows/win32/debug/exception-dispatching).

## Validation and fail-closed rules

- Both destinations must be 4-byte aligned and fully contained in guest memory.
- The exception-record and context ranges may not overlap.
- A non-null nested-record pointer must reference a full guest-mapped 80-byte record.
- Parameter count is limited to 15; a missing information array with non-zero count is rejected.
- The exception address is an explicit argument. The function does not guess it from the CPU EIP after a call into an HLE import.
- The full ranges are checked before either guest write.

Regression tests cover record fields, parameter layout and zeroed unused slots, GPR/EIP/ESP/EFLAGS/segment fields, unadvertised debug/FPU areas, invalid parameter count, misalignment, overlap and out-of-range destination.

The test is now part of `tools/tests/run_hle_host_tests.sh`, which is executed by Fast Track Gate-A.

## Boundary — not yet an SEH dispatcher

This patch does **not** allocate the structures, mutate `FS:[0]`, invoke handlers, or return handler dispositions. It does not parse the observed MSVC registration/scope metadata, implement search order, process nested exceptions, execute unwind handlers, or restore EIP/ESP/nonvolatile registers. `KERNEL32.RaiseException` and `KERNEL32.RtlUnwind` remain unbound.

The serializer is a prerequisite primitive; it is not proof that Stronghold's handlers accept the structures exactly as emitted. The next evidence must come from the locked PE's concrete handlers at `0x00540FA4` and `0x00549C68`, their callers, scope-table metadata and exact-PE handler tests.

## CI

Fast Track run `47643074880` (#4674) is the exact-code validation run for commit `a66bf897d646a32ee7637c3f049584787859e2e8`. It was pending when this note was written; no pass is asserted here.
