# Pinned pcrecomp lifter compatibility audit for the verified Stronghold HD EXE

**Date:** 2026-12-05  
**pcrecomp revision inspected:** 904ac3129d0c9d05efbeec19a1dce6abbe7f5d26  
**Stronghold HD input:** SHA-256 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0

## What the pinned toolkit provides

- PE32 analysis: tools/pe/pe_analyze.py.
- Recursive-descent x86-32 function discovery: tools/disasm/disasm32.py, seeded by the PE entry point and exports.
- Default pipeline: tools/lift/translator.py, which imports the global-register lifter (lift32.py).
- Explicit-state lifter: tools/lift/lift32_cpu.py, which emits functions taking CPU *c.
- Differential tester: tools/lift/difftest.py, which compares lifted C against Unicorn for the supported model.

## Why the default pipeline is not the Xenon integration

The default translator uses the global-register lifter, not lift32_cpu.py. Its runtime model is not reentrant and relies on host-side global register state. The explicit-state lifter is the appropriate starting point for multiple guest CPU contexts, but it is a library/CLI that consumes a separate function-bounds text file; it is not automatically wired to this repository's C17 runtime.

## ABI differences that must be resolved before generated C is linked

| Area | Pinned pcrecomp CPU ABI | Current Xenon guest runtime |
|---|---|---|
| GPRs | named eax/ecx/edx/ebx/esp/ebp/esi/edi fields | named aliases plus indexed gpr[8] view |
| Flags | discrete cf/zf/sf/of/pf/af fields | packed EFLAGS plus helpers |
| x87 | double working stack plus fpu_top | raw 10-byte 80-bit slots; no host double in the Xenon CPU state |
| XMM | typed XMM union with f32/u32/u64/i32/u16/u8 views | 128-bit integer/float bit lanes; no f64 execution path |
| Guest memory | rd/wr helpers cast guest addresses to host pointers | bounded StrongholdGuestMemory translation |
| FS/TIB | direct FS intrinsics or flat fs_base pointer | explicit guest FS base and host HLE context |
| Dispatch | pcrecomp runtime dispatch ABI | fixed-capacity guest-VA to C callback table |

These are material ABI differences, not just field renames. Copying generated C or pcrecomp's cpu.h directly into the Xenon title would reintroduce direct guest-VA pointer casts and host double assumptions.

## Exact binary observations

- The verified executable is a stripped PE32/i386 image with no COFF symbol table.
- It has no base-relocation directory and marks relocations stripped; the initial image must be mapped at preferred ImageBase 0x00400000.
- It has 14 imported DLLs and 185 import entries, including 87 Kernel32, 30 User32, 34 Miles, 11 Bink and 5 ordinal imports.
- The code section is 0x1507B6 bytes. Recursive-descent function discovery must be measured for coverage and unresolved indirect control flow before the lift can be trusted.
- The PE32 loader now permits valid unaligned raw section lengths while retaining bounded raw-offset, virtual-range and overlap checks.

## Required project-specific bridge

1. Use the pinned PE analyzer and recursive-descent disassembler on the exact executable hash. Save the PE report and function catalog as local/private build outputs.
2. Build a project-specific lifting driver around the pinned CPU lifter. Do not use the default global-register translator.
3. Patch the lifter's memory emitters so every guest load/store routes through StrongholdGuestMemory; no direct guest VA to host pointer cast is allowed.
4. Define and test an explicit generated-code ABI for named x86 registers, individual arithmetic flags, EIP, call/return, IAT dispatch, FS access and exceptions.
5. Keep x87 functions gated until the lifter emits operations against raw 80-bit state or a verified Xenon-compatible extended-precision implementation exists. Do not silently narrow the guest x87 stack to host double.
6. Differential-test each supported lifted function against Unicorn on the same input bytes before adding it to the Xenon dispatch table.
7. Only then cross-compile representative generated C with the pinned XSDK compiler and validate the resulting XEX2 under Xenia.

## Current gate

The guest memory and heap, CPU state and integer flags, call/return, EIP dispatch, PE32 mapping, generic import binding, 24 Kernel32 HLE callbacks and a host-only HLE registry are implemented as isolated modules. A minimal integer-only pcrecomp ABI adapter and deterministic lifter patch exist under tools/experimental; x87/SSE/MMX remain fail-closed. No real Stronghold function has yet been lifted, and no full-game XEX is claimed.


## Xenon bounded-memory ABI bridge — experimental only

- `StrongholdX86CpuState` exposes named x86 GPR aliases plus the indexed register view, discrete arithmetic flags, raw ten-byte x87 register snapshots, 128-bit XMM lanes, segment registers, FS guest base, and explicit guest-memory/dispatch pointers. There is no host `double` in the Xenon CPU state.
- The active integer-only adapter is `tools/experimental/pcrecomp_abi/recomp_pcrecomp_abi_guestmem.h`. The older upstream-shaped ABI is retained separately as `recomp_pcrecomp_abi_reference.h` for comparison only; neither header is part of the production XEX.
- Every active guest read/write helper takes `CPU *` and resolves the 32-bit guest VA through `StrongholdGuestMemory`; no guest VA is cast to a host pointer. FS-relative access uses checked guest-VA addition.
- LOCKed x86 32-bit operations and Kernel32 Interlocked operations share the same bounded guest-memory atomic primitives.
- Generated direct CALL/JMP sites dispatch through the fixed-capacity function table with a 1,024-level nested-dispatch guard. `RECOMP_TODO` sets a guest exception and returns instead of aborting the host process.
- `lift32_cpu_xenon.py` is a deterministic patch of the pinned pcrecomp lifter. All emitted memory-helper calls pass `CPU *`; its x87 and SSE/MMX lifter entry points currently emit `RECOMP_TODO` and do not generate floating-point helper calls. `tools/patch_pcrecomp_lifter_for_xenon.py --check` verifies reproducibility.
- `tools/experimental/pcrecomp_abi/tests/test_pcrecomp_abi.c` exercises nested lifted calls, guest reads/writes, atomic operations, and fail-closed unsupported-instruction behavior.
- `win32_hle_registry.c` provides a host-only helper to register the 24 implemented Kernel32 callbacks in both import and dispatch tables. It is not yet invoked by a PE startup/bootstrap path.

**Coverage limits:** x87, SSE and MMX execution are unsupported and fail closed. The actual executable imports 185 symbols; only 24 Kernel32 imports currently have HLE callbacks, leaving 161 unresolved. DirectDraw, Bink, Miles, WinMM and User32 adapters remain major blockers.

**Current gate:** the exact Stronghold.exe input is now hash-locked and its PE32 structure/imports have been inventoried. The Capstone recursive-descent function-catalog run and first real-function lift are still pending; the current analysis container does not have Capstone installed. No generated Stronghold game C or full-game XEX is claimed.
