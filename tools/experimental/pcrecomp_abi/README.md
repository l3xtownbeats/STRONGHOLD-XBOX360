# Experimental pcrecomp guest-memory ABI

This adapter is a host-testable experiment. It is intentionally outside
`xbox360/` and must not be added to the production Xenon XEX until the ABI,
exception, floating-point, and runtime integration gates are closed.

The header adapts the pinned pcrecomp lifter to the project's bounded guest VA
memory API. Guest VAs are never cast to host pointers. LOCKed 32-bit operations
share the same atomic lock as the Win32 Interlocked HLE. Nested lifted calls
use the explicit dispatch table and a bounded recursion depth.

The Xenon lifter emits `RECOMP_TODO` for all x87 and SSE/MMX instructions.
Those instruction families are deliberately fail-closed; no double-precision
or host floating-point implementation is being claimed.

Generated C includes `recomp_pcrecomp_abi_guestmem.h`. A host experiment can
compile with include paths `-Ixbox360 -Itools/experimental/pcrecomp_abi`.
Do not add this header or generated functions to the production CMake target.
