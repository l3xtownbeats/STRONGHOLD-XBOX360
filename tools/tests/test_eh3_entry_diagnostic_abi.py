#!/usr/bin/env python3
"""Regression guard for the pre-prologue x86 EH3 handler entry ABI."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MAIN = (ROOT / "xbox360/main.c").read_text(encoding="utf-8")
SEH = (ROOT / "xbox360/win32_seh_dispatch.c").read_text(encoding="utf-8")

marker = 'if (cpu->eip == UINT32_C(0x0053F3E0)) {'
assert MAIN.count(marker) == 1, "expected one EH3 entry diagnostic"
entry = MAIN.split(marker, 1)[1].split("\n    }", 1)[0]

# At the first instruction ESP still points at the return address. Argument 2
# (EstablisherFrame) is therefore at ESP+8, not ESP+0x20. The latter is only
# valid after the handler's SUB ESP,0x14 and PUSH EBX prologue.
assert "memory, esp, &return_address" in entry
assert "memory, esp + 8u, &establisher_frame_arg" in entry
assert "esp + 0x20u" not in entry
assert "establisher_frame_arg + 8u" in entry
assert "saved_ebx=0x%08X" in entry
assert "ebx_frame=" not in entry

# Keep the diagnostic's ABI assumption tied to the actual dispatcher frame:
# [ESP+0] return, [ESP+4] arg1, [ESP+8] EstablisherFrame.
assert "call_sp + 8u, establisher_frame_guest_va" in SEH
assert "HandlerCallFrameBytes = 6u * sizeof(uint32_t)" in SEH

print("PASS: EH3 entry diagnostic reads EstablisherFrame from pre-prologue ESP+8")
