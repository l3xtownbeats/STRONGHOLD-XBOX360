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
    "if start in (0x00460D20, 0x00530960, 0x00536003, 0x0053ED90, "
    "0x0053EE07, 0x0053EE75, 0x0053EFAC, 0x0053F15C, 0x0053F384, "
    "0x0053F3C9, 0x0053F3E0, 0x00542706, 0x00542A3C, 0x00543195):"
)
EIP_EMIT = 'out.append(f"    c->eip = 0x{ins.address:08X}u;")'


def main() -> None:
    generated = MODULE.build()
    assert TARGETS in generated, "CRT FLS/EH3 EIP trace target set drifted"
    assert EIP_EMIT in generated, "per-instruction guest EIP emission missing"
    print("PASS: exact guest EIP tracing covers FLS resolver/fallback, CRT PTD and EH3 prolog/epilog/handler")


if __name__ == "__main__":
    main()
