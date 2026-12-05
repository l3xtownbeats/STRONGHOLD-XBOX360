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
| GPRs | named eax/ecx/edx/ebx/esp/ebp/esi/edi fields | gpr[8] array |
| Flags | discrete cf/zf/sf/of/pf/af fields | packed EFLAGS plus helpers |
| x87 | double st[8] plus fpu_top | raw 10-byte 80-bit slots |
| XMM | typed XMM union with f32/f64/u32/u64/i32/u16/u8 views | byte arrays |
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

The guest memory and heap, CPU state and integer flags, call/return, EIP dispatch, PE32 mapping, import binding and 24-function Kernel32 HLE components are implemented as isolated modules. The generated-code ABI bridge and project-specific lift driver are not yet implemented. No generated Stronghold game C or full-game XEX is claimed.


## Xenon bounded-memory ABI bridge

- `StrongholdX86CpuState` now exposes pcrecomp's named x86 GPRs, discrete condition flags, XMM lane union, segment registers, x87 working stack, FS guest base, and explicit guest-memory/dispatch pointers while retaining the indexed GPR view used by existing HLE code.
- `recomp_pcrecomp_abi.h` adapts the pinned CPU helper layer. Every guest read/write helper takes `CPU *` and resolves the 32-bit guest VA through `StrongholdGuestMemory`; no guest VA is cast to a host pointer. FS-relative access also uses guest-VA bounds checks.
- LOCKed x86 word operations and Kernel32 Interlocked operations share the same bounded guest-memory atomic primitives.
- Generated direct CALL/JMP sites dispatch through the existing function table with a 1,024-level nested-dispatch guard. `RECOMP_TODO` sets a guest exception and returns instead of aborting the host process.
- `lift32_cpu_xenon.py` is a deterministic Xenon patch of the pinned pcrecomp lifter; all emitted memory-helper calls now pass `CPU *`. `tools/patch_pcrecomp_lifter_for_xenon.py --check` verifies the patched file is reproducible from the pinned upstream source.
- `test_pcrecomp_abi.c` exercises nested lifted calls, guest reads/writes, atomic operations, and fail-closed unsupported-instruction behavior.

**Known numerical limitation:** the current pcrecomp x87 working stack remains double-based. The ABI reads/writes ten-byte x87 memory operands through a double conversion; this is not bit-exact 80-bit arithmetic, and the raw ten-byte CPU snapshots are not yet synchronized at save/restore boundaries. SSE/XMM storage preserves all 128 bits.

This is the first compile-targetable bridge for pcrecomp output, not proof that the full Stronghold HD executable has been lifted or boots. The exact-input function-catalog run and first real-function compile are still pending.
