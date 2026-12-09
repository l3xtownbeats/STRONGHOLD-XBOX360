#!/usr/bin/env python3
"""Guard exact per-instruction EIP tracing for CRT FLS, PTD and SEH paths."""
from __future__ import annotations

import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PATCH = ROOT / "tools/patch_pcrecomp_lifter_for_xenon.py"
SPEC = importlib.util.spec_from_file_location("pcrecomp_xenon_patch", PATCH)
assert SPEC is not None and SPEC.loader is not None
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)

TARGETS = (
    "if start in (0x00460D20, 0x00530960, 0x0047D010, 0x00533FA0, "
    "0x00464600, 0x00462F00, 0x00464520, 0x00462D30, 0x00535701, "
    "0x00534E0D, 0x0053490A, 0x00459EC0, 0x00460400, 0x005345F2, "
    "0x00534095, 0x00536003, 0x00539E35, 0x0053ED90, 0x0053EE07, "
    "0x0053EE75, 0x0053EFAC, 0x0053F15C, 0x0053F384, 0x0053F3C9, "
    "0x0053F3E0, 0x0053F6DE, 0x0053F7A1, 0x00540885, 0x005406E5, "
    "0x005380F5, 0x00542706, 0x00542A3C, 0x00543195, 0x00544CEC):"
)
EIP_EMIT = 'out.append(f"    c->eip = 0x{ins.address:08X}u;")'


def main() -> None:
    generated = MODULE.build()
    assert TARGETS in generated, "CRT lock/lowio/FLS/EH3 EIP trace target set drifted"
    assert EIP_EMIT in generated, "per-instruction guest EIP emission missing"
    print("PASS: exact guest EIP tracing covers CRT lock/lowio startup, FLS resolver/fallback, PTD and EH3 paths")


if __name__ == "__main__":
    main()
