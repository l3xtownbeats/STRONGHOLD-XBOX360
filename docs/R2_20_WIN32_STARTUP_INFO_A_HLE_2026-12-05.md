# R2.20 — Kernel32 GetStartupInfoA HLE (2026-12-05)

## Locked executable

- Stronghold.exe: 2,787,616 bytes.
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- PE32/i386, preferred ImageBase `0x00400000`.
- Exact executable import inventory: 185 imports across 14 DLLs.

## Implementation

Registered `KERNEL32!GetStartupInfoA` as the 30th non-clock Kernel32 HLE entry. Together with the nine existing clock/WinMM imports, the current resolver now has 39 explicitly implemented bindings; 146 of the executable's 185 imports remain unresolved.

The HLE writes the documented 68-byte x86 `STARTUPINFOA` layout into guest memory, including `cb`, and returns through stdcall with one 32-bit pointer argument. The structure is zero-initialized before fields are populated. When all three process-start standard handles were supplied by the host bootstrap, it sets `STARTF_USESTDHANDLES` and fills `hStdInput`, `hStdOutput`, and `hStdError`.

The initial standard handles are captured as an immutable startup snapshot by `stronghold_win32_hle_set_standard_handles`. Later guest `SetStdHandle` calls update the current standard handles but do not rewrite the process-start snapshot returned by `GetStartupInfoA`.

## Regression coverage

- Registry and guest-dispatch test resolves `GetStartupInfoA` by exact Kernel32 module/name.
- Verifies stdcall return address and stack cleanup.
- Verifies `STARTUPINFOA.cb = 68`, `dwFlags = STARTF_USESTDHANDLES`, and all three original standard handles.
- The test calls the API after changing the current standard error handle, proving that the startup structure reflects the initial snapshot rather than mutable current state.
- Workflow-policy assertions pin the export registry entry, implementation symbol, and export count (30).

## Boundary

This is one host-testable HLE API and its regression. It does not resolve the remaining 146 imports or implement CRT process startup, file I/O, USER32, DirectDraw, DirectPlay, Bink, Miles, or the guest scheduler. The PE/recompiler/HLE modules remain isolated from the production XEX source list. No complete-game boot, physical Xbox 360 execution, or final release is claimed.
