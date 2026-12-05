# Stronghold HD — Xenon NT file backend V1

Date: 2026-12-05

## Scope

This module connects the bounded Win32 file-HLE table to the Xbox 360 kernel
file API. The guest receives synthetic Win32 handles. Those guest values map
to opaque backend tokens, while the platform adapter owns the native kernel
HANDLE. No host filesystem or POSIX file descriptor is used by the XDK path.

## Call chain

`CreateFileA` / `ReadFile` / `WriteFile` / `SetFilePointer` /
`SetEndOfFile` / `FlushFileBuffers` / `GetFileType` /
`CloseHandle`
→ `StrongholdWin32HleContext` file-handle table
→ `stronghold_platform_bind_win32_hle_file_ops()`
→ `stronghold_platform_win32_file_*`
→ Xbox kernel `NtCreateFile`, `NtQueryInformationFile`, `NtReadFile`,
`NtWriteFile`, `NtSetInformationFile`, `NtFlushBuffersFile`, `NtClose`.

After `stronghold_win32_hle_runtime_init()`, the XDK startup adapter binds
the platform operations with:

```c
stronghold_platform_bind_win32_hle_file_ops(&runtime.context);
```

The binder installs all six backend callbacks atomically from the caller's
perspective and refuses a null context. It does not initialize the PE loader
or start the game by itself.

## Path and handle rules

- All guest paths are normalized under the title's `game:/` root.
- Parent traversal above that root, foreign drive letters, malformed names,
  and unsupported overlapped I/O are rejected before reaching the kernel.
- The platform adapter also independently requires the `game:\\` prefix.
- Guest HANDLE values are separate from native kernel HANDLEs.
- Read/write transfers are bounded by the HLE transfer limit and use explicit
  64-bit file positions.
- `NtReadFile` and `NtWriteFile` offsets use the XDK `LARGE_INTEGER`
  contract. File size and end-of-file structures use the same type.
- Directory enumeration consumes XDK `OCHAR` byte names; it must not decode
  those names as UTF-16.

## Host regression coverage

`xbox360/tests/test_platform_file_xsdk.c` provides a fake Xbox-kernel surface
for the exact Nt* calls and verifies:

- title-root path conversion and rejection of paths outside `game:/`;
- open-existing, native kernel handle lifetime, signed file offsets and EOF;
- bounded reads/writes, file truncation, flush and close;
- invalid native handle rejection, including zero-length I/O;
- MAP and GM1 directory enumeration through one-byte OCHAR names;
- an end-to-end guest import call through `CreateFileA`, `ReadFile`,
  `CloseHandle`, the Win32 HLE context and the Nt* backend.

The same test compiles in Native asset/TGX CI with `-Wall -Wextra -Werror`
and in Fast Track with GCC `-fanalyzer`.

## Acceptance boundary

The fake kernel validates the host-visible contract and the backend state
machine. It is not the Microsoft XDK kernel, a Xenon emulator, or a physical
Xbox 360. A passing host test does not prove the native file API behavior on
FreeBoot/JTAG hardware.

The Win32 HLE/recompiler remains an integration subsystem; it is not yet
included in the production `STRONGHOLD_SOURCES` list as a completed PC-game
runtime. The native XEX still requires the actual game-world adapter, original
simulation integration, controller-to-engine callbacks, and real-console
acceptance before it can be called a playable Stronghold HD port.
