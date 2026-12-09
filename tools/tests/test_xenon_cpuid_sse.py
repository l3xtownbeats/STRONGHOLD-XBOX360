#!/usr/bin/env python3
"""Guard the guest CPUID/SSE2 paths required by the original PE startup probe."""
from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LIFTER = ROOT / "third_party/pcrecomp/tools/lift/lift32_cpu_xenon.py"
CPU = ROOT / "xbox360/recomp_cpu.c"


def main() -> None:
    source = LIFTER.read_text(encoding="utf-8")
    cpu = CPU.read_text(encoding="utf-8")

    assert 'if m == "cpuid":' in source, "CPUID must have a guest translation"
    assert "0x756E6547u" in source and "0x49656E69u" in source and "0x6C65746Eu" in source, (
        "CPUID leaf 0 must return the ordered GenuineIntel vendor words"
    )
    assert "c->edx = 0x06008001u;" in source, (
        "CPUID leaf 1 must expose only implemented FPU/CMOV/SSE/SSE2 features"
    )
    assert 'SSE_MOV128 = frozenset({"movaps", "movups", "movapd"' in source
    sse_start = source.index("    def sse(self, insn):")
    assert not source[sse_start:sse_start + 180].lstrip().startswith(
        'def sse(self, insn):\\n        return [f\'RECOMP_TODO'
    ), "SSE translator must not be disabled by an early TODO return"
    assert "if m in SSE_MOV128:" in source, "128-bit movapd register/memory copies must be translated"
    for guest_va in (
        "0x00460D20", "0x00530960", "0x00536003", "0x00539E35",
        "0x0053F6DE", "0x0053F7A1", "0x00540885", "0x005406E5",
        "0x005380F5", "0x00542706", "0x00542A3C", "0x00543195",
        "0x00544CEC",
    ):
        assert guest_va in source, f"fault-path EIP tracing missing {guest_va}"
    assert "unsupported SSE/MMX" not in source[sse_start:sse_start + 180], (
        "SSE path still contains the fail-closed stub"
    )

    # The PE's CPUID probe toggles EFLAGS.ID (bit 21) before issuing CPUID.
    # Pack/unpack must preserve non-arithmetic flags so the probe can detect
    # the virtual CPUID implementation.
    assert "flags = cpu->eflags & ~STRONGHOLD_X86_ARITH_FLAGS;" in cpu
    assert "cpu->eflags = value | STRONGHOLD_X86_FIXED;" in cpu

    print("XENON_CPUID_SSE2_TRANSLATION_PASS leaf0=vendor leaf1=SSE2 movapd=enabled eflags_id=preserved")


if __name__ == "__main__":
    main()
