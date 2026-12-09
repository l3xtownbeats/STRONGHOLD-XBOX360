#!/usr/bin/env python3
"""Guard post-dispatch nonvolatile-register diagnostics for the CRT crash."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def main() -> None:
    cpu = (ROOT / "xbox360/recomp_cpu.h").read_text(encoding="utf-8")
    dispatch = (ROOT / "xbox360/recomp_dispatch.c").read_text(encoding="utf-8")
    main_c = (ROOT / "xbox360/main.c").read_text(encoding="utf-8")
    for field in (
        "dispatch_trace_ecx_after",
        "dispatch_trace_edx_after",
        "dispatch_trace_ebx_after",
        "dispatch_trace_esi_after",
        "dispatch_trace_edi_after",
    ):
        assert field in cpu and field in dispatch, f"missing after-register field: {field}"
    assert "FULL_CLOSURE_DISPATCH_REGS_AFTER va=0x%08X" in main_c
    assert "trace_va == UINT32_C(0x00542706)" in main_c
    assert "trace_va == UINT32_C(0x005426E4)" in main_c
    assert "trace_va == UINT32_C(0xF00002F0)" in main_c
    assert "guest_va == UINT32_C(0x005426E4)" in dispatch
    assert "guest_va == UINT32_C(0xF00002F0)" in dispatch
    assert "guest_va == UINT32_C(0x018084D0)" in dispatch
    assert "trace_va == UINT32_C(0x018084D0)" in main_c
    for va in (
        "0x0047D010", "0x00464600", "0x00462F00",
        "0x00462D30", "0x004613A0",
        "0x00535706", "0x00536990", "0x00536B14",
    ):
        assert f"guest_va == UINT32_C({va})" in dispatch
        assert f"trace_va == UINT32_C({va})" in main_c
    for target in ("0x00542644", "0x005425D3", "0x00539E75"):
        assert f"trace_va == UINT32_C({target})" in main_c
    assert "trace_va <= UINT32_C(0xF0000FFF)" in main_c
    print("PASS: post-call GPR snapshots cover CRT callee and HLE thunks")


if __name__ == "__main__":
    main()
