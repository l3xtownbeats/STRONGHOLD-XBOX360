# Stronghold HD — clock and WinMM HLE slice V1

Date: 2026-12-05

## Exact source evidence

The target executable is the supplied Stronghold HD PE32 image:

- Size: 2,787,616 bytes
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`
- Architecture: PE32 / Intel i386
- Preferred image base: `0x00400000`

The import inventory identifies the Kernel32 timing APIs `GetTickCount`,
`QueryPerformanceCounter`, and `QueryPerformanceFrequency`, plus WinMM
`timeGetTime`, `timeGetDevCaps`, `timeBeginPeriod`, `timeEndPeriod`,
`timeSetEvent`, and `timeKillEvent`.

The inspected HD initialization path requests a periodic WinMM timer with a
50 ms interval, a 10 ms resolution request, user value zero, and callback VA
`0x00467F70`. The timer is later cancelled with `timeKillEvent` and the
period request is released with `timeEndPeriod`.

## Implemented host-testable slice

- One injected monotonic microsecond clock backs GetTickCount/timeGetTime and
  QueryPerformanceCounter. QueryPerformanceFrequency is fixed at 1,000,000
  ticks per second, matching the microsecond counter unit.
- DWORD millisecond results wrap through normal 32-bit truncation.
- `timeGetDevCaps` returns the bounded two-DWORD period range 1–1000 ms.
- `timeBeginPeriod` and `timeEndPeriod` maintain per-period reference counts.
  The strictest active period is queryable by the platform host; the HLE does
  not claim that a hardware timer resolution has already changed.
- `timeSetEvent` accepts only the observed periodic function-callback mode,
  validates the callback and scheduler adapter, and allocates from a bounded
  eight-entry timer table. `timeKillEvent` cancels a live timer.
- The scheduler pump coalesces missed periods instead of producing an
  unbounded catch-up burst.
- The callback executor clones the guest x86 CPU state, pushes the five
  WinMM arguments plus a synthetic return VA, invokes the guest dispatcher,
  and checks that stdcall cleanup restored ESP and returned to the sentinel.
- Nine import names can be registered atomically into the PE import table and
  guest-function dispatcher using caller-reserved stub VAs. The project does
  not hardcode a guest address range for these stubs.

## Acceptance boundaries

The callback test binds a synthetic host test function at the source callback
VA solely to verify x86 stack order, five argument values, dispatch, and
`ret 0x14` cleanup. It is not a translated copy of the proprietary routine
at `0x00467F70`.

The real callback is not yet a completed lift, and its audio/Miles callees
are not all implemented. Until those guest functions are recovered and
registered, the callback executor fails closed and the timer is disabled.
The host scheduler must explicitly call the pump and bind the existing
`stronghold_clock_hle_platform_monotonic_read` adapter (or another verified
monotonic source) plus a guest callback executor.

`clock_hle.c` remains outside the production `STRONGHOLD_SOURCES` list.
These changes do not constitute a complete PE runtime, a full game XEX, a
physical FreeBoot/RGH/JTAG test, or a playable port acceptance result.
