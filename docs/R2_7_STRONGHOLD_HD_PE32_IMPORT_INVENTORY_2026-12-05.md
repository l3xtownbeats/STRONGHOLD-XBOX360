# Stronghold HD PE32 import inventory

**Input SHA-256:** 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0  
**Input size:** 2,787,616 bytes  
**Extraction source:** Stronghold HD.rar (SHA-256 6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82)  
**Method:** GNU objdump PE import-table inspection; cross-check target is the bounded PE32 import parser.

## Summary

- 14 imported DLL modules.
- 185 imported symbols total.
- 180 imports by name and 5 by ordinal.
- Kernel32: 87; User32: 30; Miles MSS32: 34; Bink: 11.
- This inventory is not evidence that these APIs are implemented on Xenon.

## Per-module imports

### SHFOLDER.dll — 1
SHGetFolderPathA

### WSOCK32.dll — 4 (ordinal imports)
Ordinal 52, 57, 115, 116.

### WINMM.dll — 6
timeGetDevCaps, timeBeginPeriod, timeSetEvent, timeKillEvent, timeEndPeriod, timeGetTime

### DDRAW.dll — 1
DirectDrawCreate

### DPLAYX.dll — 1 (ordinal import)
Ordinal 1.

### KERNEL32.dll — 87
FlushFileBuffers, GetUserDefaultLCID, GetLocaleInfoA, EnumSystemLocalesA, IsValidLocale, QueryPerformanceCounter, QueryPerformanceFrequency, GetVersionExA, GlobalUnlock, GlobalFree, GlobalLock, GlobalAlloc, CreateDirectoryA, GetFileAttributesA, FindClose, FindNextFileA, FileTimeToDosDateTime, FindFirstFileA, GetTimeZoneInformation, GlobalHandle, GetTickCount, CloseHandle, GetLastError, CreateMutexA, SetCurrentDirectoryA, GetModuleFileNameA, FreeLibrary, CompareStringA, GetModuleHandleA, GetStringTypeA, GetSystemDirectoryA, GetEnvironmentStrings, InterlockedExchange, SetLastError, GetConsoleOutputCP, WriteConsoleA, CreateFileA, SetStdHandle, GetFileType, SetHandleCount, GetStdHandle, HeapReAlloc, VirtualAlloc, VirtualFree, HeapCreate, HeapDestroy, HeapSize, GetCurrentThreadId, TlsFree, TlsSetValue, TlsAlloc, TlsGetValue, GetOEMCP, GetACP, LCMapStringA, GetStartupInfoA, GetProcessHeap, GetCommandLineA, ExitProcess, RtlUnwind, SetFilePointer, RaiseException, IsDebuggerPresent, SetUnhandledExceptionFilter, GetWindowsDirectoryA, FreeEnvironmentStringsA, UnhandledExceptionFilter, GetCurrentProcess, TerminateProcess, GetCurrentProcessId, InterlockedDecrement, LoadLibraryA, SetEndOfFile, Sleep, InitializeCriticalSection, SetEnvironmentVariableA, GetConsoleMode, GetConsoleCP, DeleteCriticalSection, EnterCriticalSection, WriteFile, ReadFile, HeapAlloc, HeapFree, GetSystemTimeAsFileTime, LeaveCriticalSection, InterlockedIncrement

### USER32.dll — 30
MessageBoxA, WaitMessage, PostMessageA, BeginPaint, EndPaint, PostQuitMessage, DefWindowProcA, LoadCursorA, GetAsyncKeyState, DispatchMessageA, TranslateMessage, GetMessageA, PeekMessageA, GetSystemMetrics, CreateWindowExA, RegisterClassA, LoadIconA, ReleaseDC, GetDC, GetCursorPos, SetCursor, SetFocus, UpdateWindow, SetWindowPos, AdjustWindowRect, SetRect, ClientToScreen, GetClientRect, GetForegroundWindow, LoadCursorFromFileA

### GDI32.dll — 1
GetDeviceCaps

### comdlg32.dll — 2
GetSaveFileNameA, GetOpenFileNameA

### ADVAPI32.dll — 3
RegQueryValueExA, RegCloseKey, RegOpenKeyExA

### SHELL32.dll — 1
ShellExecuteA

### ole32.dll — 3
CoCreateInstance, CoUninitialize, CoInitialize

### binkw32.dll — 11
_BinkOpenMiles@4, _BinkSetSoundSystem@8, _BinkClose@4, _BinkOpen@8, _BinkSetVolume@12, _BinkDoFrame@4, _BinkPause@8, _BinkDDSurfaceType@4, _BinkCopyToBuffer@28, _BinkNextFrame@4, _BinkWait@4

### mss32.dll — 34
_AIL_close_stream@4, _AIL_set_redist_directory@4, _AIL_startup@0, _AIL_waveOutOpen@16, _AIL_allocate_sample_handle@4, _AIL_minimum_sample_buffer_size@12, _AIL_mem_alloc_lock@4, _AIL_init_sample@4, _AIL_set_sample_type@12, _AIL_stream_status@4, _AIL_set_sample_playback_rate@8, _AIL_open_stream@12, _AIL_set_stream_loop_count@8, _AIL_start_stream@4, _AIL_sample_buffer_ready@4, _AIL_load_sample_buffer@16, _AIL_release_sample_handle@4, _AIL_mem_free_lock@4, _AIL_close_digital_driver@4, _AIL_shutdown@0, _AIL_resume_sample@4, _AIL_pause_stream@8, _AIL_stop_sample@4, _AIL_set_named_sample_file@20, _AIL_start_sample@4, _AIL_set_sample_pan@8, _AIL_set_sample_loop_count@8, _AIL_file_read@8, _AIL_file_size@4, _AIL_set_sample_volume@8, _AIL_set_stream_volume@8, _AIL_sample_status@4, _AIL_end_sample@4, _AIL_set_sample_adpcm_block_size@8

## HLE implementation priority

1. Kernel32 process/runtime foundations: memory/heap, TLS, critical sections, interlocked operations, time, file and directory I/O, locale/code-page behavior, module lookup and error state.
2. User32/GDI32 window/message compatibility, or a headless/windowless replacement layer if code analysis proves the game can run without a real Win32 desktop.
3. COM/common dialogs/registry/shell/SHFolder compatibility as actually exercised.
4. Winsock and DirectPlay networking: determine whether single-player can safely disable these paths; do not silently return success from required network initialization.
5. Bink and Miles: replace with Xbox-native video/audio adapters while preserving call contracts and timing; do not fake successful playback or audio state.

## Current implementation boundary

The current runtime has generic import resolution, ordinal support, IAT patching and guest-VA dispatch. The current HLE slice implements 24 Kernel32 calls: GetLastError, SetLastError, GetProcessHeap, HeapCreate, HeapDestroy, HeapAlloc, HeapFree, HeapReAlloc, HeapSize, VirtualAlloc, VirtualFree, TlsAlloc, TlsFree, TlsGetValue, TlsSetValue, GetCurrentThreadId, GetCurrentProcessId, InterlockedIncrement, InterlockedDecrement, InterlockedExchange, InitializeCriticalSection, DeleteCriticalSection, EnterCriticalSection and LeaveCriticalSection. All other imports must remain explicitly unresolved until a real HLE implementation or a deliberate, source-backed optional-feature stub exists.


## Limits of the current 17-call HLE slice

- Process heap and private heaps use fixed-capacity host metadata and guest-VA arenas. Private HeapCreate heaps are capped at 16 MiB and do not grow dynamically.
- VirtualAlloc currently supports a null requested base, MEM_RESERVE | MEM_COMMIT, common protection constants, page alignment and zero-filled memory. It does not yet track/enforce page protections, commit/decommit transitions or arbitrary requested addresses.
- TLS supports 64 indices and 16 logical guest threads. The runtime must assign stable logical thread IDs; thread creation, thread teardown and thread-local destructor callbacks are not implemented.
- GetCurrentProcessId returns a deterministic process ID of 1. GetCurrentThreadId returns the CPU context's logical thread ID (default 1).
- Heap/private-heap and TLS metadata operations are serialized by an HLE metadata spinlock that invokes the optional host-yield callback while contended. The three imported Interlocked operations use a separate spinlock over bounded little-endian guest reads/writes; this does not synchronize with non-HLE writers. Critical sections use a 64-entry guest-address registry, recursive ownership by logical thread ID and the optional host-yield callback; without a callback, contending EnterCriticalSection spins. Mutexes and a full host-thread scheduler remain unimplemented; do not claim complete multithreaded Win32 compatibility.
- The process heap must be initialized and attached by the future runtime bootstrap in a guest VA range that does not overlap the loaded PE image.

These APIs are a bounded compatibility layer, not a complete Win32 implementation. Every unsupported import must still fail closed until its actual use is understood.
