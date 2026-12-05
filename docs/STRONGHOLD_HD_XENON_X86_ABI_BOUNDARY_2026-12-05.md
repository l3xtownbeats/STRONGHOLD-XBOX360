# Xenon x86 ABI boundary — experimental pcrecomp adapter quarantine

**Date:** 2026-12-05

The production guest CPU state in `xbox360/recomp_cpu.h` stores x87 register payloads as raw ten-byte values (`x87_raw[8][10]`). This preserves the guest 80-bit extended-precision representation without depending on the host or Xenon C `double` ABI.

The older pcrecomp adapter contained double-based helpers for x87 and scalar SSE operations and referenced the former `CPU.st[]` representation. It was not linked by the Xenon CMake target and was incompatible with the current CPU state. Leaving it under `xbox360/` caused the runtime-contract gate to treat experimental host-double code as production Xenon code.

That prototype has been moved to:

`tools/experimental/pcrecomp_abi/recomp_pcrecomp_abi_reference.h`

It is retained only as historical research material. It is not a production header, must not be included by `xbox360/`, and must not be compiled into a Xenon XEX. The runtime scanner intentionally excludes `tools/`.

## Remaining x87 work

- Implement explicit software operations over the raw 80-bit guest payload, or a separately audited deterministic extended-precision backend that is valid for Xenon.
- Preserve x87 control/status/tag/top semantics and exception behavior required by lifted code.
- Replace all double-based pcrecomp helper signatures before generated code is compiled for the console.
- Add bit-exact test vectors for normal, subnormal, zero, infinity, NaN, signed zero, rounding modes, and exception flags.

Until those items are complete, x87-dependent lifted functions remain unsupported. The quarantine fixes the runtime-source boundary; it does not implement x87 execution.
