# Stronghold HD — Bink/Miles import-to-export cross-check

**Audit date:** 2026-12-05  
**Executable:** `Stronghold.exe`, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Method:** GNU `objdump -p` on the exact executable and both DLL files extracted from the same `Stronghold HD.rar`.

## Exact DLL identities

| DLL | Bytes | SHA-256 | Named exports |
|---|---:|---|---:|
| `binkw32.dll` | 310,835 | `ee68dcf51e8e3b482f9fb5ef617f44a2d9e970d03f3ed21fe26d40cd63c57a48` | 84 |
| `Mss32.dll` | 348,160 | `2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd` | 351 |

Both DLL hashes match the pinned `phys-winner/pc_decomp_strhld` reference input hashes byte-for-byte.

## Import-name resolution

<badge label="45/45 matched" color="success" />

| Import module | Named imports from EXE | Matching named exports in exact DLL |
|---|---:|---:|
| `binkw32.dll` | 11 | 11 |
| `Mss32.dll` | 34 | 34 |

No missing import names were observed.

### Bink imports

`_BinkOpenMiles@4`, `_BinkSetSoundSystem@8`, `_BinkClose@4`, `_BinkOpen@8`, `_BinkSetVolume@12`, `_BinkDoFrame@4`, `_BinkPause@8`, `_BinkDDSurfaceType@4`, `_BinkCopyToBuffer@28`, `_BinkNextFrame@4`, `_BinkWait@4`

### Miles imports

`_AIL_close_stream@4`, `_AIL_set_redist_directory@4`, `_AIL_startup@0`, `_AIL_waveOutOpen@16`, `_AIL_allocate_sample_handle@4`, `_AIL_minimum_sample_buffer_size@12`, `_AIL_mem_alloc_lock@4`, `_AIL_init_sample@4`, `_AIL_set_sample_type@12`, `_AIL_stream_status@4`, `_AIL_set_sample_playback_rate@8`, `_AIL_open_stream@12`, `_AIL_set_stream_loop_count@8`, `_AIL_start_stream@4`, `_AIL_sample_buffer_ready@4`, `_AIL_load_sample_buffer@16`, `_AIL_release_sample_handle@4`, `_AIL_mem_free_lock@4`, `_AIL_close_digital_driver@4`, `_AIL_shutdown@0`, `_AIL_resume_sample@4`, `_AIL_pause_stream@8`, `_AIL_stop_sample@4`, `_AIL_set_named_sample_file@20`, `_AIL_start_sample@4`, `_AIL_set_sample_pan@8`, `_AIL_set_sample_loop_count@8`, `_AIL_file_read@8`, `_AIL_file_size@4`, `_AIL_set_sample_volume@8`, `_AIL_set_stream_volume@8`, `_AIL_sample_status@4`, `_AIL_end_sample@4`, `_AIL_set_sample_adpcm_block_size@8`

## What this establishes

- The exact executable's Bink/Miles import names are present in the exact matching DLL exports.
- The two DLLs are byte-identical to the pinned DLL inputs used by the public pcrecomp reference.
- The linker-visible symbol identities can be used as evidence for a future guest import registry. The decorated suffixes (for example `@12`) are preserved exactly.

## What this does not establish

- No DLL function has been executed by the Xbox 360 port.
- No Bink or Miles function has been lifted, recompiled for PowerPC, or replaced by an XDK-native implementation.
- Export presence alone does not establish call signatures, structure layouts, callback behavior, threading, audio buffer semantics, or timing equivalence.
- The five ordinal imports in `WSOCK32.dll` and `DPLAYX.dll` remain unresolved by this Bink/Miles cross-check.

The next safe step is a per-function call-site/signature audit, starting with startup/shutdown and file/audio stream lifetimes. Do not bind these symbols to empty or generic success stubs.
