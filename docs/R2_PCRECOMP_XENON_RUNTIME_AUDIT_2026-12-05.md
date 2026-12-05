# R2 — pcrecomp output and Xenon runtime feasibility

**Date:** 2026-12-05  
**Target:** Xbox 360 Xenon / PowerPC, XEX2  
**Status:** architecture audit complete; no PPC lift backend exists in the inspected upstream tree.

## Findings from the actual pcrecomp sources

Inspected upstream files:
- `tools/lift/lift32_cpu.py`
- `runtime/recomp32_cpu/cpu.h`
- `cmake/pcrecomp_gen.cmake`
- `phys-winner/pc_decomp_strhld/tools/lift.py`
- `phys-winner/pc_decomp_strhld/config/inputs.json`
- `phys-winner/pc_decomp_strhld/port.example.json`

### 1. The lift is x86-32 semantics expressed as C, not a PowerPC binary translator

The CPU-struct lifter emits C functions with an explicit `CPU *c` argument. Guest state includes:
- eight 32-bit GPRs and EIP;
- x86 condition flags;
- an eight-entry x87 stack represented as doubles;
- eight 128-bit XMM registers;
- segment selector storage and an FS/TIB base.

This is a useful architecture-neutral starting point: the compiler can compile the generated C for Xenon. But the current runtime is explicitly designed around a **32-bit host process**, where guest virtual addresses are also real host pointers and data sections are mapped at their original VAs. That direct-dereference memory model is not portable to an Xbox XEX merely by changing the compiler.

### 2. Mandatory Xenon runtime work

| Area | Existing upstream assumption | Required Xbox 360 work |
|---|---|---|
| Guest memory | `uint32_t` guest address cast directly to host pointer | Explicit guest VA → mapped guest-region translation; bounds checks and little-endian loads/stores |
| PE image | image/data mapped at original guest VAs | PE section loader into a guest address-space arena; relocations and IAT binding |
| Calls/dispatch | generated C functions + dispatch tables | Xenon-compiled dispatch table with verified guest address mapping |
| Win32 imports | Android/Linux Win32 HLE or native Win32 | Import census, then Xbox-native implementations or narrow compatibility shims |
| Threads/TLS | host thread/TIB and FS base | Xbox thread/TLS model; no Windows TIB assumptions |
| Exceptions | x86 SEH/FS chain model | Explicit exception policy; unsupported SEH paths must trap, not silently continue |
| x87/SSE | software state in CPU struct | Verify emitted helpers and floating-point edge cases under Xenon compiler; XMM remains data, not hardware SIMD |
| Atomics | host compiler atomics / lock helpers | Xenon-supported atomic primitives and ordering validation |
| Filesystem | host paths and Win32 file APIs | game:/ read-only assets + device:/storage save paths |
| Audio/video/input | DirectSound/Bink/Win32 devices | XAudio/XDK audio, video decision, XInput/gamepad integration |

### 3. Build-system incompatibility

The upstream CMake helper compiles generated C with `-O0` by default, disables warnings for generated sources, and adds `-fwrapv` for GCC/Clang. Its documented toolchains are MSVC/clang-cl/GCC/Clang host builds. It does not declare an XDK/Xenon backend or `xsdk_add_xex` integration.

For this project, generated translation units must be added to the existing pinned-XSDK CMake target using the XSDK toolchain. Do not copy upstream CMake flags blindly: verify which flags the pinned `powerpc-xsdk-elf-gcc` accepts, then keep strict warnings on handwritten bridge/runtime code while isolating generated-code warnings.

### 4. Immediate implementation order

**R2.1 — Guest memory API (first code milestone):**
- Define a guest address type `uint32_t` and a bounded guest memory object.
- Implement little-endian `read8/16/32/64` and `write8/16/32/64`.
- Reject unmapped, overflowing, and out-of-range accesses.
- Add host tests for boundary, alignment-independent reads, and overflow.
- Do not use raw `(uintptr_t)guest_va` dereferences.

**R2.2 — CPU state portability:**
- Port only the CPU state and arithmetic helpers needed by the first real lifted function.
- Confirm Xenon compiler support for the required C language and 64-bit integer operations.
- Keep x87/SSE operations software-emulated until individually verified.

**R2.3 — PE loader + import table:**
- Parse the exact HD PE headers and sections.
- Relocate into a guest address arena.
- Build an explicit IAT resolver; unresolved imports fail loudly with module + symbol.

**R2.4 — One-function vertical slice:**
- Select a small, deterministic, non-UI lifted function with no unresolved imports.
- Compare x86 reference output against host C-lift output.
- Compile the same generated C with pinned XSDK.
- Execute it under Xenia and compare the same golden input/output trace.
- Only then expand to engine functions and UI/game systems.

## 5. Hard blockers retained

- The user's HD EXE SHA-256 has not yet been proven equal to the upstream Stronghold HD input lock `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede`.
- The upstream Stronghold port targets Android ARM64, not Xenon.
- The current Xbox repository's XEX remains a diagnostic scaffold; no original lifted Stronghold engine code is currently integrated.
- No physical-console validation is claimed.

## Engineering decision

**Proceed with a small, testable Xenon guest-memory/runtime layer before attempting to compile the entire lifted game.** The current direct-pointer runtime cannot be transplanted safely. A bounded guest-address translation layer is the first required change; the original game's full import/API surface must be inventoried before any compatibility claim.

No proprietary EXE, DLL, game asset, or generated game code is included in this document.
