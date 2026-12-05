# Stronghold HD — PE32 import inventory

**Audit date:** 2026-12-05  
**Source:** Library archive `Stronghold HD.rar` → `Stronghold.exe`  
**Archive SHA-256:** `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`  
**Executable:** 2,787,616 bytes  
**Executable SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Static parser used for this report:** GNU `objdump -p`

## PE32 image identity

| Field | Verified value |
|---|---:|
| Format / machine | PE32 / Intel i386 (`0x014c`) |
| Linker timestamp | 2013-10-31 10:19:01 UTC |
| ImageBase | `0x00400000` |
| Entry point | RVA `0x001394d4`, VA `0x005394d4` |
| SizeOfImage | `0x012ab000` (19,578,880 bytes) |
| SizeOfHeaders | `0x00001000` |
| SectionAlignment / FileAlignment | `0x1000` / `0x1000` |
| Subsystem | Windows GUI |
| Characteristics | `0x0103` — relocations stripped |
| Import directory | RVA `0x00164264`, size `0x12c` |
| IAT directory | RVA `0x00152000`, size `0x31c` |
| Base relocation directory | RVA `0`, size `0` |
| TLS directory | RVA `0`, size `0` |
| Delay-import directory | RVA `0`, size `0` |

### Sections

| Section | RVA | Virtual size | Raw offset | Raw size | Characteristics |
|---|---:|---:|---:|---:|---:|
| `.text` | `0x00001000` | `0x001507b6` | `0x00001000` | `0x00151000` | `0x60000020` |
| `.rdata` | `0x00152000` | `0x000134e0` | `0x00152000` | `0x00014000` | `0x40000040` |
| `.data` | `0x00166000` | `0x010dd240` | `0x00166000` | `0x000da000` | `0xc0000040` |
| `.rsrc` | `0x01244000` | `0x000662b8` | `0x00240000` | `0x00067000` | `0x40000040` |

## Import totals

<badge label="185 imports" color="info" /> across **14 DLL modules**: 180 imports by name and 5 by ordinal.

| DLL module | Named imports | Ordinal imports | Total |
|---|---:|---:|---:|
| `SHFOLDER.dll` | 1 | 0 | 1 |
| `WSOCK32.dll` | 0 | 4 | 4 |
| `WINMM.dll` | 6 | 0 | 6 |
| `DDRAW.dll` | 1 | 0 | 1 |
| `DPLAYX.dll` | 0 | 1 | 1 |
| `KERNEL32.dll` | 87 | 0 | 87 |
| `USER32.dll` | 30 | 0 | 30 |
| `GDI32.dll` | 1 | 0 | 1 |
| `comdlg32.dll` | 2 | 0 | 2 |
| `ADVAPI32.dll` | 3 | 0 | 3 |
| `SHELL32.dll` | 1 | 0 | 1 |
| `ole32.dll` | 3 | 0 | 3 |
| `binkw32.dll` | 11 | 0 | 11 |
| `mss32.dll` | 34 | 0 | 34 |

## Complete import list

### `SHFOLDER.dll`
`SHGetFolderPathA`

### `WSOCK32.dll`
Ordinal imports: `#52`, `#57`, `#115`, `#116`

### `WINMM.dll`
`timeGetDevCaps`, `timeBeginPeriod`, `timeSetEvent`, `timeKillEvent`, `timeEndPeriod`, `timeGetTime`

### `DDRAW.dll`
`DirectDrawCreate`

### `DPLAYX.dll`
Ordinal import: `#1`

### `KERNEL32.dll`
`FlushFileBuffers`, `GetUserDefaultLCID`, `GetLocaleInfoA`, `EnumSystemLocalesA`, `IsValidLocale`, `QueryPerformanceCounter`, `QueryPerformanceFrequency`, `GetVersionExA`, `GlobalUnlock`, `GlobalFree`, `GlobalLock`, `GlobalAlloc`, `CreateDirectoryA`, `GetFileAttributesA`, `FindClose`, `FindNextFileA`, `FileTimeToDosDateTime`, `FindFirstFileA`, `GetTimeZoneInformation`, `GlobalHandle`, `GetTickCount`, `CloseHandle`, `GetLastError`, `CreateMutexA`, `SetCurrentDirectoryA`, `GetModuleFileNameA`, `FreeLibrary`, `CompareStringA`, `GetModuleHandleA`, `GetStringTypeA`, `GetSystemDirectoryA`, `GetEnvironmentStrings`, `InterlockedExchange`, `SetLastError`, `GetConsoleOutputCP`, `WriteConsoleA`, `CreateFileA`, `SetStdHandle`, `GetFileType`, `SetHandleCount`, `GetStdHandle`, `HeapReAlloc`, `VirtualAlloc`, `VirtualFree`, `HeapCreate`, `HeapDestroy`, `HeapSize`, `GetCurrentThreadId`, `TlsFree`, `TlsSetValue`, `TlsAlloc`, `TlsGetValue`, `GetOEMCP`, `GetACP`, `LCMapStringA`, `GetStartupInfoA`, `GetProcessHeap`, `GetCommandLineA`, `ExitProcess`, `RtlUnwind`, `SetFilePointer`, `RaiseException`, `IsDebuggerPresent`, `SetUnhandledExceptionFilter`, `GetWindowsDirectoryA`, `FreeEnvironmentStringsA`, `UnhandledExceptionFilter`, `GetCurrentProcess`, `TerminateProcess`, `GetCurrentProcessId`, `InterlockedDecrement`, `LoadLibraryA`, `SetEndOfFile`, `Sleep`, `InitializeCriticalSection`, `SetEnvironmentVariableA`, `GetConsoleMode`, `GetConsoleCP`, `DeleteCriticalSection`, `EnterCriticalSection`, `WriteFile`, `ReadFile`, `HeapAlloc`, `HeapFree`, `GetSystemTimeAsFileTime`, `LeaveCriticalSection`, `InterlockedIncrement`

### `USER32.dll`
`MessageBoxA`, `WaitMessage`, `PostMessageA`, `BeginPaint`, `EndPaint`, `PostQuitMessage`, `DefWindowProcA`, `LoadCursorA`, `GetAsyncKeyState`, `DispatchMessageA`, `TranslateMessage`, `GetMessageA`, `PeekMessageA`, `GetSystemMetrics`, `CreateWindowExA`, `RegisterClassA`, `LoadIconA`, `ReleaseDC`, `GetDC`, `GetCursorPos`, `SetCursor`, `SetFocus`, `UpdateWindow`, `SetWindowPos`, `AdjustWindowRect`, `SetRect`, `ClientToScreen`, `GetClientRect`, `GetForegroundWindow`, `LoadCursorFromFileA`

### `GDI32.dll`
`GetDeviceCaps`

### `comdlg32.dll`
`GetSaveFileNameA`, `GetOpenFileNameA`

### `ADVAPI32.dll`
`RegQueryValueExA`, `RegCloseKey`, `RegOpenKeyExA`

### `SHELL32.dll`
`ShellExecuteA`

### `ole32.dll`
`CoCreateInstance`, `CoUninitialize`, `CoInitialize`

### `binkw32.dll`
`_BinkOpenMiles@4`, `_BinkSetSoundSystem@8`, `_BinkClose@4`, `_BinkOpen@8`, `_BinkSetVolume@12`, `_BinkDoFrame@4`, `_BinkPause@8`, `_BinkDDSurfaceType@4`, `_BinkCopyToBuffer@28`, `_BinkNextFrame@4`, `_BinkWait@4`

### `mss32.dll`
`_AIL_close_stream@4`, `_AIL_set_redist_directory@4`, `_AIL_startup@0`, `_AIL_waveOutOpen@16`, `_AIL_allocate_sample_handle@4`, `_AIL_minimum_sample_buffer_size@12`, `_AIL_mem_alloc_lock@4`, `_AIL_init_sample@4`, `_AIL_set_sample_type@12`, `_AIL_stream_status@4`, `_AIL_set_sample_playback_rate@8`, `_AIL_open_stream@12`, `_AIL_set_stream_loop_count@8`, `_AIL_start_stream@4`, `_AIL_sample_buffer_ready@4`, `_AIL_load_sample_buffer@16`, `_AIL_release_sample_handle@4`, `_AIL_mem_free_lock@4`, `_AIL_close_digital_driver@4`, `_AIL_shutdown@0`, `_AIL_resume_sample@4`, `_AIL_pause_stream@8`, `_AIL_stop_sample@4`, `_AIL_set_named_sample_file@20`, `_AIL_start_sample@4`, `_AIL_set_sample_pan@8`, `_AIL_set_sample_loop_count@8`, `_AIL_file_read@8`, `_AIL_file_size@4`, `_AIL_set_sample_volume@8`, `_AIL_set_stream_volume@8`, `_AIL_sample_status@4`, `_AIL_end_sample@4`, `_AIL_set_sample_adpcm_block_size@8`

## Engineering implications

- This is a Windows x86 GUI program, not a Xenon executable. A native Xbox 360 port must translate/recompile guest code and provide an intentional x86 runtime boundary; changing PE metadata or attempting to execute this PE directly on Xenon is not a port.
- The image has the `RELOCS_STRIPPED` flag and an empty base relocation directory. The currently identified executable must be mapped at its preferred base `0x00400000`; it cannot be rebased using PE relocations.
- The import surface extends well beyond Kernel32: window/message and input APIs, DirectDraw/DirectPlay, COM, multimedia timing, Bink video and Miles audio are all imported.
- Five imports are ordinal-only: WSOCK32 `#52/#57/#115/#116` and DPLAYX `#1`. Their semantics must be resolved from matching export tables or evidenced call sites; ordinal values must not be assigned guessed function names.
- The exact HD-archive `binkw32.dll` and `Mss32.dll` were separately inspected: all **11/11 Bink** and **34/34 Miles** named EXE imports exist in the corresponding DLL export tables. Their SHA-256 values also match the pinned pcrecomp reference DLLs. This proves name/export presence and byte identity only, not runtime compatibility or audio/video behavior on Xenon.

## Validation boundary

This inventory was produced from the exact Library executable above using GNU `objdump -p`. It is independent of the C PE32 loader's synthetic unit test: this report does **not** claim that the C loader parsed this exact proprietary file, that its imports were bound, or that any imported API has been implemented. No Stronghold functions have yet been generated as C from this executable by this milestone.

The public reference lifter `phys-winner/pc_decomp_strhld` expects a different `Stronghold.exe` (4,755,456 bytes; SHA-256 `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede`). Its address seeds/hooks must not be reused on this 2,787,616-byte executable without a new version-matched profile.
