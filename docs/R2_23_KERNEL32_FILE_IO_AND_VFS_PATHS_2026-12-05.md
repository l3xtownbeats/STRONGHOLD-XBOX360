# R2.23 — Bounded Kernel32 file I/O HLE and title-root path normalization (2026-12-05)

## New explicit imports

Seven Kernel32 imports are now registered in the PE/HLE compatibility table:

- CreateFileA
- ReadFile
- WriteFile
- SetFilePointer
- SetEndOfFile
- FlushFileBuffers
- GetFileType

The guest receives bounded synthetic handles. The real backend handle remains opaque behind injected open/read/write/resize/flush/close callbacks. CloseHandle detects HLE file handles and delegates closure to the file backend; unknown handles continue through the separate generic handle callback.

Transfers are bounded by STRONGHOLD_WIN32_HLE_MAX_FILE_TRANSFER; overlapped I/O is rejected, guest buffers are copied with bounded guest-memory helpers, and invalid handles/permissions/buffer ranges set explicit Win32 errors instead of returning fake success.

## Path mapping

CreateFileA paths are normalized beneath the title VFS root game:/:
- absolute game:/... and game:\\... paths are accepted;
- relative paths are resolved from the guest current directory, defaulting to the title root;
- slash and backslash separators normalize to /;
- . segments are removed;
- .. is allowed only while it stays inside the title root;
- foreign drive letters, drive-relative paths, and traversal above game:/ are rejected.

SetCurrentDirectoryA currently accepts only the proven title root. Subdirectory existence checks still require the eventual platform adapter.

## Host regression coverage

xbox360/tests/test_win32_hle_file.c supplies a fake backend and verifies:
- relative Windows path resolution to game:/data/sample.dat;
- correct synthetic-handle allocation and lifecycle;
- bounded file reads and writes with guest-memory copies;
- signed seek offsets from beginning/current/end;
- end-of-file truncation, flush, disk file type and close;
- rejection of root traversal without calling the file backend;
- backend open failure and LastError reporting.

The registry regression also reserves the nine clock/WinMM stubs after all 39 Kernel32 exports; the prior fixed clock base overlapped the expanded import table.

## Current coverage

The locked PC image has 185 imports. The current registry exposes 39 non-clock HLE exports plus nine clock/WinMM exports: 48 bindings, leaving 137 imports unresolved. The resolver remains fail-closed for missing symbols.

## Critical platform boundary

These file APIs do not yet provide a production Xenon filesystem adapter. The Xbox 360 XDK/Free60 adapter must still map the callback contract to real title-volume handles, define read/write policy for game data and save data, and pass XDK/Xenia/physical-console checks. The PE/HLE runtime also remains isolated from the normal production XEX source list, so these host-tested functions do not yet start the original PC game. No full-game or console acceptance is claimed.