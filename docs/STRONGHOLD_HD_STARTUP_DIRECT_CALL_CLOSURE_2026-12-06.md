# Stronghold HD 1.11 startup direct-call closure audit

Date: 2026-12-06  
Exact PE32 SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
CFG source: PCRecomp workflow run `47607603461`, artifact `15970540485`, ZIP SHA-256 `9194afb7aabcf8f528e0b697c016370d549bb998de12e9d666ccc59e2e7e90dd`  
Startup C source: workflow run `47607573521`, artifact `15969624472`, ZIP SHA-256 `be22a87c6573e855b41139721257ba502a3bdd3c745f6dba544d58f5278ba29f`  
Generated startup C SHA-256: `8b95eb29ee3a81b7ec6aa8aedb703b27a56ebf23be7aedd1796748a34161f005` (95,077 bytes; zero `RECOMP_TODO`; per-instruction exception guards included). Host object SHA-256: `dd6904fb4d62c927d2c1f198cdd7c91560dbc8fdc1b77400eac8cd59cf2099ee` (40,016 bytes, ELF64 x86-64 relocatable).

## Direct-call closure

Seeds: PE entrypoint `0x005394D4`, security-cookie helper `0x00548079`, CRT startup `0x005392F4`, WinMain candidate `0x00530960`.

| Metric | Result |
|---|---:|
| Reachable start rows through direct CALL edges | **1,411** |
| Additional start rows beyond the four seeds | 1,407 |
| Unique direct code-call targets | 1,409 |
| Direct code-call references | 4,979 |
| Direct targets absent from start-entry catalog | **0** |
| Indirect CALL sites in the closure | **619** |

This is a lower bound. The analysis follows direct CALL edges only, and filters each function's instruction records to its declared `[address,end)` lift extent. It does not traverse indirect calls, jump tables, vtables, callbacks or dynamic module loading.

## Indirect call sites

| Kind | Sites |
|---|---:|
| Absolute IAT call sites | 278 |
| Unique direct `CALL [IAT]` slots referenced | 124 |
| Other memory-indirect calls | 28 |
| Register-indirect calls | 309 |
| Other operand forms | 4 |

The four-function generated startup C contains 113 direct dispatch references (89 unique targets; all 89 are in the recovered catalog) and 29 indirect dispatch references. It now compiles to a host object with the fault-guarded Xenon ABI patch. The four generated bodies are still only the entry layer, not a complete startup runtime.

## IAT/HLE coverage in this closure

The direct-call closure contains 146 distinct absolute IAT slots referenced by any operand. Static name/ordinal comparison against the current HLE registry resolves 100 and leaves **46 unresolved** (68.49% / 31.51%). Of these, 124 slots are direct `CALL [IAT]` operands (88 covered / 36 unresolved); 22 more are function-pointer loads or import thunks (12 covered / 10 unresolved). This is still a lower bound because register-indirect targets are not fully dataflow-resolved.

| Module | All IAT references | Bound | Unresolved |
|---|---:|---:|---:|
| KERNEL32.dll | 70 | 69 | 1 |
| USER32.dll | 25 | 25 | 0 |
| WINMM.dll | 4 | 4 | 0 |
| binkw32.dll | 10 | 0 | 10 |
| mss32.dll | 27 | 0 | 27 |
| ole32.dll | 2 | 0 | 2 |
| WSOCK32.dll | 4 | 0 | 4 |
| DPLAYX.dll | 1 | 0 | 1 |
| DDRAW.dll | 1 | 1 | 0 |
| GDI32.dll | 1 | 1 | 0 |
| SHFOLDER.dll | 1 | 0 | 1 |
| **Total** | **146** | **100** | **46** |

### Unresolved imports actually referenced by this closure

| Module | Import | IAT VA |
|---|---|---|
| KERNEL32.dll | RaiseException | 0x0055211C |
| SHFOLDER.dll | SHGetFolderPathA | 0x00552190 |
| binkw32.dll | _BinkSetSoundSystem@8 | 0x00552248 |
| binkw32.dll | _BinkClose@4 | 0x0055224C |
| binkw32.dll | _BinkOpen@8 | 0x00552250 |
| binkw32.dll | _BinkDoFrame@4 | 0x00552258 |
| binkw32.dll | _BinkDDSurfaceType@4 | 0x00552260 |
| binkw32.dll | _BinkCopyToBuffer@28 | 0x00552264 |
| binkw32.dll | _BinkNextFrame@4 | 0x00552268 |
| binkw32.dll | _BinkWait@4 | 0x0055226C |
| mss32.dll | _AIL_close_stream@4 | 0x00552280 |
| mss32.dll | _AIL_set_redist_directory@4 | 0x00552284 |
| mss32.dll | _AIL_startup@0 | 0x00552288 |
| mss32.dll | _AIL_waveOutOpen@16 | 0x0055228C |
| mss32.dll | _AIL_minimum_sample_buffer_size@12 | 0x00552294 |
| mss32.dll | _AIL_init_sample@4 | 0x0055229C |
| mss32.dll | _AIL_set_sample_type@12 | 0x005522A0 |
| mss32.dll | _AIL_stream_status@4 | 0x005522A4 |
| mss32.dll | _AIL_set_sample_playback_rate@8 | 0x005522A8 |
| mss32.dll | _AIL_open_stream@12 | 0x005522AC |
| mss32.dll | _AIL_set_stream_loop_count@8 | 0x005522B0 |
| mss32.dll | _AIL_start_stream@4 | 0x005522B4 |
| mss32.dll | _AIL_sample_buffer_ready@4 | 0x005522B8 |
| mss32.dll | _AIL_load_sample_buffer@16 | 0x005522BC |
| mss32.dll | _AIL_set_named_sample_file@20 | 0x005522DC |
| mss32.dll | _AIL_set_sample_pan@8 | 0x005522E4 |
| mss32.dll | _AIL_set_sample_loop_count@8 | 0x005522E8 |
| mss32.dll | _AIL_file_read@8 | 0x005522EC |
| mss32.dll | _AIL_file_size@4 | 0x005522F0 |
| mss32.dll | _AIL_set_sample_volume@8 | 0x005522F4 |
| mss32.dll | _AIL_set_stream_volume@8 | 0x005522F8 |
| mss32.dll | _AIL_sample_status@4 | 0x005522FC |
| mss32.dll | _AIL_end_sample@4 | 0x00552300 |
| mss32.dll | _AIL_set_sample_adpcm_block_size@8 | 0x00552304 |
| ole32.dll | CoCreateInstance | 0x0055230C |
| ole32.dll | CoInitialize | 0x00552314 |


### Additional unresolved IAT pointer/thunk references (not direct CALL [IAT])

| Module | Import | IAT VA | Reference VA / kind |
|---|---|---|---|
| DPLAYX.dll | ordinal 1 — DirectPlayCreate | 0x00552018 | 0x0053191E / JMP thunk |
| WSOCK32.dll | ordinal 52 — gethostbyname | 0x00552230 | 0x00531906 / JMP thunk |
| WSOCK32.dll | ordinal 57 — gethostname | 0x00552234 | 0x0053190C / JMP thunk |
| WSOCK32.dll | ordinal 115 — WSAStartup | 0x00552238 | 0x00531912 / JMP thunk |
| WSOCK32.dll | ordinal 116 — WSACleanup | 0x0055223C | 0x00531900 / JMP thunk |
| binkw32.dll | _BinkOpenMiles@4 | 0x00552244 | 0x0040830C / function-pointer load |
| binkw32.dll | _BinkSetVolume@12 | 0x00552254 | 0x004083F1 / function-pointer load |
| mss32.dll | _AIL_allocate_sample_handle@4 | 0x00552290 | 0x00469000 / function-pointer load |
| mss32.dll | _AIL_mem_alloc_lock@4 | 0x00552298 | 0x0046909F / function-pointer load |
| mss32.dll | _AIL_start_sample@4 | 0x005522E0 | 0x00466947 / JMP thunk |

## Earliest unresolved IAT call depths

Depth is the shortest direct-CALL path from the four seed functions (breadth-first traversal); indirect calls are not traversed. The 36 unresolved imports used by direct `CALL [IAT]` instructions account for **51 IAT call references across 21 caller functions**. Ten additional unresolved imports are referenced as function-pointer loads or import thunks.

| Module | Call sites | Unique imports | Caller functions | Min depth | Max depth |
|---|---:|---:|---:|---:|---:|
| mss32.dll | 32 | 24 | 10 | 1 | 4 |
| binkw32.dll | 14 | 8 | 6 | 1 | 5 |
| ole32.dll | 2 | 2 | 2 | 1 | 2 |
| SHFOLDER.dll | 1 | 1 | 1 | 3 | 3 |
| KERNEL32.dll | 2 | 1 | 2 | 5 | 9 |

Three unresolved module families are reached at depth 1 directly from WinMain candidate 0x00530960:

- Miles initialization from 0x00468F70: AIL_set_redist_directory, AIL_startup, AIL_waveOutOpen and AIL_minimum_sample_buffer_size.
- Bink frame path from 0x004084B0 / 0x004086B0: BinkWait, BinkDoFrame, BinkNextFrame and BinkCopyToBuffer.
- COM initialization from 0x0045D6E0: CoInitialize. CoCreateInstance is reached at depth 2 from 0x0046A4F0.

This means audio, video and COM are present in the earliest direct-call neighborhood of WinMain. They cannot be treated as late optional features without additional runtime evidence. SHGetFolderPathA is first reached at depth 3; RaiseException appears at depths 5 and 9.

## Engineering conclusion

The four startup functions are not sufficient to start the game. The direct-call lower bound is 1,411 functions, with 619 indirect CALL sites. The direct-call closure references 146 absolute IAT slots by any operand; 46 are unresolved. Of these, 36 are direct CALL imports (24 Miles, 8 Bink, 2 OLE32, SHFolder and RaiseException), and 10 more are pointer/thunk references (DirectPlayCreate, four Winsock ordinals, BinkOpenMiles/BinkSetVolume and three Miles exports). Network failure paths may be optional for single-player but are not runtime-proven. Audio/video and all remaining ABI paths require real implementations and validation; fake-success stubs are not acceptable.

The next translation stage should use the recovered direct-call closure as a prioritization seed, then resolve indirect targets (especially IAT slots, vtables and callbacks) before attempting full startup. The 1,411 functions are not all lifted yet; the current startup C artifact contains only four function bodies.

## Limitations and release impact

- HLE coverage is a static name/ordinal match, not semantic or runtime proof.
- Indirect call targets are not resolved by this report.
- The 61 PE imports not observed in these direct-call IAT sites may still be reached through other functions or dynamic paths.
- No guest DLL was loaded or executed.
- No generated function was registered in production dispatch.
- No original-game runtime, gameplay, Xenia render acceptance or physical-console test is demonstrated.

JTAG/GOD release gates remain open.


## Generated-code acceptance evidence

- PCRecomp workflow run `47607603461` passed the catalog bounds audit and the generated leaf differential gate.
- Leaf function `0x0054AAC5`: 53-byte body; generated C SHA-256 `aae2cb1da08ed864f41b0742be81f19079577d4f1f102c4ae94379765f456556`; 28 per-instruction exception guards; zero `RECOMP_TODO`.
- Differential result: `pcrecomp-generated Stronghold leaf differential: PASS (2007 cases)`. Compared GPRs, EIP, architectural flags, packed EFLAGS, full 8 KiB guest memory and guest-memory fault behavior against the manual host reference.
- Startup-lift workflow run `47607573521` passed: all four expected symbols present, zero TODO markers, and host object compilation succeeded. The object is ELF64 x86-64 and is only a host syntax/object artifact, not a Xenon executable.
- These are bounded translation tests only. They do not prove the 1,411-function startup closure, 619 indirect calls, 36 unresolved IAT imports, full guest ABI, audio/video module behavior, SEH or gameplay.
