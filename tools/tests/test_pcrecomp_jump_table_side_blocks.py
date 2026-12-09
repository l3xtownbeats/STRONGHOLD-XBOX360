#!/usr/bin/env python3
"""Regression for PE32 jump-table arms that begin mid-linear-disassembly."""

from __future__ import annotations

import importlib.util
from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[2]
LIFTER_DIR = ROOT / "third_party" / "pcrecomp" / "tools" / "lift"
LIFTER_PATH = LIFTER_DIR / "lift32_cpu_xenon.py"

if not LIFTER_PATH.is_file():
    raise SystemExit(f"missing generated Xenon lifter: {LIFTER_PATH}")

sys.path.insert(0, str(LIFTER_DIR))
spec = importlib.util.spec_from_file_location("lift32_cpu_xenon_test", LIFTER_PATH)
if spec is None or spec.loader is None:
    raise SystemExit("cannot load generated Xenon lifter")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

# This fixture deliberately mirrors the failure mode in Stronghold's memcpy
# jump table: the final table dword makes linear decoding start a bogus
# instruction at 0x0040101F, consuming the real arm entry at 0x00401020.
base = 0x00401000
module.IMAGE_BASE = 0x00400000
image_size = 0x00002000
code = bytearray([0x90] * 0x60)
code[0:7] = bytes.fromhex("ff248510104000")  # jmp dword ptr [eax*4 + 0x00401010]
targets = (base + 0x44, base + 0x20, base + 0x30, base + 0x30)
for index, target in enumerate(targets):
    offset = 0x10 + index * 4
    code[offset:offset + 4] = int(target).to_bytes(4, "little")
# This is a valid, register-preserving epilogue tail entered by the switch.
code[0x20:0x27] = bytes.fromhex("8b45085e5fc9c3")

def read_va(guest_va: int, size: int) -> bytes:
    offset = guest_va - base
    if offset < 0 or offset + size > len(code):
        raise ValueError(f"unmapped fixture read {guest_va:#x}+{size:#x}")
    return bytes(code[offset:offset + size])

lifter = module.Lifter("switch-fixture.exe", image_size, read_va=read_va)
linear_starts = {ins.address for ins in lifter.md.disasm(bytes(code), base)}
mid_instruction_target = base + 0x20
if mid_instruction_target in linear_starts:
    raise SystemExit("fixture error: target unexpectedly aligns in linear decode")

generated = lifter.lift_function(bytes(code), base)
required = (
    "if (_jt == GVA(0x00401020)) goto L_00401020;",
    "L_00401020:",
    "/* 00401020: mov eax, dword ptr [ebp + 8] */",
    "/* 00401023: pop esi */",
    "/* 00401024: pop edi */",
    "goto L_00401025;",
    "/* 00401025: leave */",
    "/* 00401026: ret */",
)
missing = [item for item in required if item not in generated]
if missing:
    raise SystemExit("mid-instruction switch-target regression: missing " + repr(missing))
if "dispatch(c, 0x00401020u); return;" in generated:
    raise SystemExit("mid-instruction switch target still escapes as an external dispatch")

print("PCRECOMP_MID_INSTRUCTION_JUMP_TABLE_SIDE_BLOCKS=PASS")
