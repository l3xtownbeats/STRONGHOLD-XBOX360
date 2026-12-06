# Stronghold HD — Bink/Miles/SHFolder import-to-export cross-check

**Audit date:** 2026-12-06 (Bink/Miles source hashes originally audited on 2026-12-05)  
**Executable:** `Stronghold.exe`, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Method:** GNU `objdump -p` on the exact executable and both DLL files extracted from the same `Stronghold HD.rar`.

## Exact DLL identities

The HD archive also supplies `shfolder.dll`, which resolves the executable's single `SHGetFolderPathA` import by exact export name. Its identity and relocation metadata were added in the 2026-12-06 follow-up audit.

| DLL | Bytes | SHA-256 | Named exports |
|---|---:|---|---:|
| `binkw32.dll` | 310,835 | `ee68dcf51e8e3b482f9fb5ef617f44a2d9e970d03f3ed21fe26d40cd63c57a48` | 84 |
| `Mss32.dll` | 348,160 | `2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd` | 351 |
| `shfolder.dll` | 22,800 | `fd3f175e7d31a16e116616ab29c1b672ae4ed08d397fac014d1279b969af3b68` | 2 |

Both DLL hashes match the pinned `phys-winner/pc_decomp_strhld` reference input hashes byte-for-byte.

## Import-name resolution

<badge label="46/46 matched" color="success" />

| Import module | Named imports from EXE | Matching named exports in exact DLL |
|---|---:|---:|
| `binkw32.dll` | 11 | 11 |
| `Mss32.dll` | 34 | 34 |

No missing import names were observed in the three bundled modules.

### Bink imports

`_BinkOpenMiles@4`, `_BinkSetSoundSystem@8`, `_BinkClose@4`, `_BinkOpen@8`, `_BinkSetVolume@12`, `_BinkDoFrame@4`, `_BinkPause@8`, `_BinkDDSurfaceType@4`, `_BinkCopyToBuffer@28`, `_BinkNextFrame@4`, `_BinkWait@4`

### SHFolder import

`SHGetFolderPathA`

### Miles imports

`_AIL_close_stream@4`, `_AIL_set_redist_directory@4`, `_AIL_startup@0`, `_AIL_waveOutOpen@16`, `_AIL_allocate_sample_handle@4`, `_AIL_minimum_sample_buffer_size@12`, `_AIL_mem_alloc_lock@4`, `_AIL_init_sample@4`, `_AIL_set_sample_type@12`, `_AIL_stream_status@4`, `_AIL_set_sample_playback_rate@8`, `_AIL_open_stream@12`, `_AIL_set_stream_loop_count@8`, `_AIL_start_stream@4`, `_AIL_sample_buffer_ready@4`, `_AIL_load_sample_buffer@16`, `_AIL_release_sample_handle@4`, `_AIL_mem_free_lock@4`, `_AIL_close_digital_driver@4`, `_AIL_shutdown@0`, `_AIL_resume_sample@4`, `_AIL_pause_stream@8`, `_AIL_stop_sample@4`, `_AIL_set_named_sample_file@20`, `_AIL_start_sample@4`, `_AIL_set_sample_pan@8`, `_AIL_set_sample_loop_count@8`, `_AIL_file_read@8`, `_AIL_file_size@4`, `_AIL_set_sample_volume@8`, `_AIL_set_stream_volume@8`, `_AIL_sample_status@4`, `_AIL_end_sample@4`, `_AIL_set_sample_adpcm_block_size@8`

## What this establishes

- The exact executable's Bink/Miles/SHFolder import names are present in the exact matching DLL exports.
- The Bink and Miles DLLs are byte-identical to the pinned DLL inputs used by the public pcrecomp reference.
- The current `pe32_image.c` mapper supports PE32 HIGHLOW relocations and ABSOLUTE padding; all three relevant DLL relocation tables contain only those types.
- The linker-visible symbol identities can be used as evidence for a future guest import registry. The decorated suffixes (for example `@12`) are preserved exactly.

## What this does not establish

- No DLL function has been executed by the Xbox 360 port.
- No Bink or Miles function has been lifted, recompiled for PowerPC, or replaced by an XDK-native implementation.
- Export presence alone does not establish call signatures, structure layouts, callback behavior, threading, audio buffer semantics, or timing equivalence.
- The five ordinal imports in `WSOCK32.dll` and `DPLAYX.dll`, plus 11 other Win32/OLE imports, remain without bundled export-name candidates.

## DLL loader constraints

| DLL | Preferred ImageBase | Entry RVA | SizeOfImage | Imports | Relocation entries |
|---|---:|---:|---:|---:|---:|
| `binkw32.dll` | `0x30000000` | `0x0002DAC5` | `0x0006D000` | 107 | 10,234 (`HIGHLOW` 10,202; `ABSOLUTE` 32) |
| `Mss32.dll` | `0x21100000` | `0x0002F6B5` | `0x0005E000` | 132 | 10,504 (`HIGHLOW` 10,468; `ABSOLUTE` 36) |
| `shfolder.dll` | `0x71300000` | `0x000027F6` | `0x00008000` | 47 | 162 (`HIGHLOW` 161; `ABSOLUTE` 1) |

Bink and Miles also import 239 Win32 APIs between them. The existing PE32 code maps one image, enumerates its imports and applies HIGHLOW relocations; it does not yet implement guest-module dependency order, export-directory lookup, forwarded exports, DLL initialization or `LoadLibrary`/`FreeLibrary`. `unicows.dll` (258,352 bytes; SHA-256 `f06f36fa03a5db4980c9d1120ada1d9e558515be73eff5b7cd34c48c0d9afd35`) is present in the archive but is not a direct import of the main executable; its 863 imports across 14 modules keep it outside the initial load set until dynamic-load evidence exists.

## Residual imports

The 46 export-name matches are among the 62 names currently unresolved by the HLE registry. The 16 imports without bundled export candidates are: `WSOCK32` ordinals 52, 57, 115 and 116; `DPLAYX` ordinal 1; `KERNEL32!RaiseException`, `KERNEL32!RtlUnwind`; `COMDLG32!GetSaveFileNameA`, `COMDLG32!GetOpenFileNameA`; `ADVAPI32!RegQueryValueExA`, `ADVAPI32!RegCloseKey`, `ADVAPI32!RegOpenKeyExA`; `SHELL32!ShellExecuteA`; `OLE32!CoCreateInstance`, `OLE32!CoUninitialize`, `OLE32!CoInitialize`.

**Coverage accounting:** existing HLE name/ordinal table 123/185; exact bundled-DLL export-name candidates 46/62 of the HLE-unbound set; combined static name-resolution potential 169/185 (91.35%). Actual runtime binding remains 123/185 until the guest DLL loader, dependency imports and initialization are implemented and tested.

The next safe step is a per-function call-site/signature audit, starting with Bink and Miles startup/shutdown and file/audio stream lifetimes. Do not bind these symbols to empty or generic success stubs.
