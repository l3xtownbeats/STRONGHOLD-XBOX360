# R2.16 — Runtime WinMM timer-pump entry point (2026-12-05)

Added `stronghold_win32_hle_runtime_pump_timers`, the scheduler-facing entry point for delivering due WinMM timers. It validates runtime initialization and clock/callback wiring, delegates to the bounded HLE timer queue, and converts the dispatched callback count to the public `size_t` interface. The runtime regression checks the idle/no-active-timer path and output-count initialization.

The function must be called by a future guest scheduler or main loop. This commit does not invent a scheduler: the current translated dispatcher only invokes registered function entries and is not a complete x86 instruction execution loop. Timer callbacks remain fail-closed if their guest target is not a recovered dispatch entry.


## Integration follow-up — 2026-12-11

The experimental full-closure guest worker now calls
`stronghold_win32_hle_runtime_pump_timers` after each successful translated
dispatch step. Due callbacks therefore run serially on the guest worker using
the runtime's cloned x86 callback context; the main guest EIP/ESP remain owned
by the original worker. A missing or failing callback target remains fail-closed
and marks the guest runtime faulted. The Full Closure policy regression now
asserts that the pump is positioned after successful dispatch/status handling
and before the worker heartbeat. This connects the existing timer HLE to the
experimental scheduler; it does not claim that Miles audio is fully implemented
or that the timer-driven audio callback has passed Xenia or console playback.
