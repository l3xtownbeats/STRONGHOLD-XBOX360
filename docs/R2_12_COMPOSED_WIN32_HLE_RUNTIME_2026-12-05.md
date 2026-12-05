# R2.12 — Composed Win32 HLE runtime (2026-12-05)

## What changed

The previous HLE work provided three separate pieces: a fixed-capacity import binding table, a guest function dispatch table, and 24 implemented Kernel32 callbacks. This change adds `win32_hle_runtime.c/.h` to compose those pieces into one caller-owned runtime object.

The runtime:
- owns a `StrongholdWin32HleContext`, 24 import bindings and 24 dispatch entries;
- initializes the context against the caller's bounded guest-memory arena;
- registers only the 24 implemented Kernel32 exports;
- attaches a CPU state to the same guest memory and dispatch table, setting the host-only HLE context pointer;
- binds caller-supplied PE import descriptors through the existing all-or-nothing IAT binder;\n- exposes a direct mapped-image path that calls the PE32 loader's bounded import collector and binder.

## Regression coverage

`test_win32_hle_runtime.c` verifies:
1. Runtime initialization with fixed synthetic stub addresses.
2. A supported `KERNEL32!GetLastError` import alongside unsupported `KERNEL32!CreateFileA` fails closed.
3. The unresolved import index is reported and neither IAT slot is modified by the failed bind.
4. Binding the supported import alone writes the expected guest stub VA.
5. CPU attachment and dispatch execute the HLE callback, return the expected EAX value and clean up the x86 stdcall stack correctly.

The test is included in both Fast Track and Native Asset/TGX regression workflows. The runtime is host-tested and intentionally remains outside the production Xenon XEX target.

## Remaining limitations

This is not a complete Win32 compatibility layer. It does not resolve the remaining 161 imports in the locked Stronghold HD executable. User32/window/message handling, DirectDraw, DirectPlay, Winsock, WinMM timer behavior, Miles Sound System, Bink video, and the remaining Kernel32 APIs still require implementations or verified adapters. Import binding correctly refuses to launch with unresolved symbols; no dummy success stubs are installed.

No claim is made that the complete Stronghold executable currently starts, renders, plays audio/video, or runs on Xbox 360.
