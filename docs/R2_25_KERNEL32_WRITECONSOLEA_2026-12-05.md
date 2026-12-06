# R2.25 — Kernel32 WriteConsoleA HLE (2026-12-05)

## Import closed

The locked Stronghold HD PE32 imports `KERNEL32.dll!WriteConsoleA`. It is registered as a stdcall HLE entry point.

## Contract

- Uses the x86 five-argument WINAPI stack contract (20 bytes).
- Accepts only configured standard output and standard error handles; input, arbitrary and disk-file handles are rejected.
- Requires a non-null `lpNumberOfCharsWritten`, requires `lpReserved == NULL`, and bounds writes to the HLE's 8 MiB transfer cap.
- Copies bytes from checked guest memory before invoking the injected sink; the callback never receives a guest VA.
- Reports partial writes, propagates callback errors and returns `ERROR_CALL_NOT_IMPLEMENTED` when no platform sink is installed.
- Zero-length writes to a configured output handle succeed without calling the backend.

## Tests

The file-HLE regression exercises full and partial writes, backend failure, invalid handles, invalid reserved argument, missing backend and zero-length writes.

## Platform boundary

The callback contract is host-testable. The production Xenon startup still needs to attach a real diagnostic/output sink. This does not claim an interactive Win32 console on Xbox or resolve `LoadLibraryA`, `FreeLibrary`, `RaiseException` and `RtlUnwind`. No fake-success handlers are installed.
