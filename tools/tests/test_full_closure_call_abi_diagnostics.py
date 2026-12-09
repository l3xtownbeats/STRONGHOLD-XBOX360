#!/usr/bin/env python3
"""Guard the bounded call-ABI trace for the current CRT guest fault."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def main() -> None:
    cpu = (ROOT / "xbox360/recomp_cpu.h").read_text(encoding="utf-8")
    dispatch = (ROOT / "xbox360/recomp_dispatch.c").read_text(encoding="utf-8")
    main_c = (ROOT / "xbox360/main.c").read_text(encoding="utf-8")

    assert "STRONGHOLD_X86_DISPATCH_TRACE_STACK_WORDS = 8u" in cpu
    for field in (
        "dispatch_trace_eax_before",
        "dispatch_trace_ecx_before",
        "dispatch_trace_edx_before",
        "dispatch_trace_ebx_before",
        "dispatch_trace_esi_before",
        "dispatch_trace_edi_before",
    ):
        assert field in cpu and field in dispatch, f"missing register snapshot: {field}"

    for address in ("00530960", "00536003", "00543195", "00542A3C", "00542706"):
        marker = f"0x{address}"
        assert marker in dispatch, f"dispatch ABI capture missing {marker}"
        assert marker in main_c, f"ABI trace output missing {marker}"

    assert "FULL_CLOSURE_CALL_ABI va=0x%08X" in main_c
    assert "stack_mask=0x%02X" in main_c
    assert "w7=%08X" in main_c
    print("PASS: bounded x86 register/stack ABI snapshots cover CRT file-open fault path")


if __name__ == "__main__":
    main()
