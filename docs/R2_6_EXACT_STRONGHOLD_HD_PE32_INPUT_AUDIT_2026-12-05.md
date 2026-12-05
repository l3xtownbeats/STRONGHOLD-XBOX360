# Stronghold HD executable — exact PE32 input audit

**Audit date:** 2026-12-05  
**Source:** Library archive Stronghold HD.rar  
**Scope:** identify and hash the exact PC executable before any static recompilation.

## Verified source identity

| Item | Value |
|---|---|
| Source archive | Stronghold HD.rar |
| Archive bytes | 132,672,590 |
| Archive SHA-256 | 6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82 |
| Extracted executable | Stronghold.exe |
| Executable bytes | 2,787,616 |
| Executable SHA-256 | 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0 |

The executable was extracted from the archived HD source and hashed independently. The executable itself is not copied into the public repository.

## PE32 layout

| Field | Verified value |
|---|---:|
| Format | PE32 / Intel i386 / Windows GUI |
| COFF machine | 0x014C |
| PE optional magic | 0x010B |
| Image base | 0x00400000 |
| Entry-point RVA | 0x001394D4 |
| Entry-point VA | 0x005394D4 |
| SizeOfImage | 0x012AB000 |
| SizeOfHeaders | 0x00001000 |
| SectionAlignment | 0x1000 |
| FileAlignment | 0x1000 |
| Sections | 4 |
| Import directory | RVA 0x00164264, size 0x12C |
| IAT directory | RVA 0x00152000, size 0x31C |
| Base relocations | absent; COFF says relocations stripped |
| TLS directory | absent |
| Security directory | file offset 0x002A7000, size 0x1920 |

### Sections

| Section | RVA / VA | Raw file offset | Raw bytes | Characteristics |
|---|---:|---:|---:|---|
| .text | 0x1000 / 0x00401000 | 0x1000 | 0x1507B6 | code, read-only |
| .rdata | 0x152000 / 0x00552000 | 0x152000 | 0x134E0 | read-only data |
| .data | 0x166000 / 0x00566000 | 0x166000 | 0xDA000 | read/write data |
| .rsrc | 0x1244000 / 0x01644000 | 0x240000 | 0x662B8 | read-only resources |

**Important loader compatibility finding:** section raw offsets are aligned to FileAlignment, but raw section lengths are not rounded to 0x1000. The .text raw length is 0x1507B6, for example. A PE32 loader must not reject an otherwise bounded section solely because SizeOfRawData modulo FileAlignment is nonzero. The repository PE32 parser was corrected and a regression fixture was added.

## Imported DLLs

The executable has 14 import descriptors:

- SHFOLDER.dll
- WSOCK32.dll
- WINMM.dll
- DDRAW.dll
- DPLAYX.dll
- KERNEL32.dll
- USER32.dll
- GDI32.dll
- comdlg32.dll
- ADVAPI32.dll
- SHELL32.dll
- ole32.dll
- binkw32.dll
- mss32.dll

This is not a small Kernel32-only port. The imported surface includes legacy DirectDraw/DirectPlay, Winsock, Windows UI/GDI/common dialogs, COM, Bink video and Miles audio. The current HLE code provides 24 Kernel32 calls: GetLastError, SetLastError, GetProcessHeap, HeapCreate, HeapDestroy, HeapAlloc, HeapFree, HeapReAlloc, HeapSize, VirtualAlloc, VirtualFree, TlsAlloc, TlsFree, TlsGetValue, TlsSetValue, GetCurrentThreadId, GetCurrentProcessId, InterlockedIncrement, InterlockedDecrement, InterlockedExchange, InitializeCriticalSection, DeleteCriticalSection, EnterCriticalSection and LeaveCriticalSection. The remaining imports are unimplemented.

## Static recompilation input mismatch

The upstream phys-winner/pc_decomp_strhld input lock previously audited in this project expects SHA-256:

8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede

That locked executable is 4,755,456 bytes. It does **not** match this verified HD executable (2,787,616 bytes; SHA-256 90436b1c...). Therefore:

- Do not reuse the upstream generated C, function addresses, or analysis database for this executable.
- The exact HD executable is now identified and available for a separately pinned lifting run.
- A pcrecomp configuration must be generated from this exact input, and all emitted code must be audited against this hash.
- The current guest CPU, PE32 loader, import binder, call/return stack and two-function HLE slice are infrastructure only; no generated Stronghold game code has been produced or executed yet.

## Next technical gates

1. Pin this executable hash as the only accepted static-lifting input.
2. Run an x86 PE/function/CFG inventory on this exact binary and validate the lifter's supported instruction set.
3. Produce a small lifted-function vertical slice from a known, side-effect-limited function and compare results against an independent x86 reference.
4. Expand HLE by the actual import inventory, beginning with Kernel32 memory/heap/thread/TLS/time/file APIs before DirectDraw, DirectPlay, Bink and Miles.
5. Cross-compile the lifted C for Xenon and test under Xenia before any physical Freeboot claim.

No proprietary executable bytes are committed to this repository. No complete game port, full HLE coverage, Xenia run or physical-console launch is claimed.
