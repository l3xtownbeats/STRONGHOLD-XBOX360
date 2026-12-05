# R2.13 — Composed Kernel32 + clock HLE runtime (2026-12-05)

## Runtime composition

The caller-owned host runtime now reserves 33 import bindings and dispatch entries: the 24 implemented Kernel32 exports plus the nine existing clock/WinMM exports. The clock handlers are registered at the next nine synthetic guest stub addresses, with overflow and address-stride validation performed before initialization.

On CPU attachment, the runtime installs the platform monotonic microsecond clock and a guest callback dispatcher for WinMM timers. Timer callbacks execute through the translated x86 dispatch table on a private CPU snapshot; guest addresses are never cast to host function pointers. The host scheduler still must call the timer pump, and the callback target must have a recovered dispatch entry before a timer can execute.

## Regression coverage

The runtime regression now checks all 33 registered imports and dispatch entries, verifies unsupported imports still fail closed without partially writing the IAT, exercises the existing GetLastError path, and executes GetTickCount through the newly composed dispatch table. The CI host compile links the existing clock and monotonic-clock implementations.

## Scope and limitations

This remains an experimental host-side HLE runtime. Registering nine clock APIs does not resolve unrelated imports or implement DirectDraw, User32, DirectPlay, Winsock, Miles Sound System, or Bink. The locked Stronghold executable still has unresolved imports, and no claim is made that it boots or runs on Xbox 360. This runtime is not added to the production Xenon XEX.
