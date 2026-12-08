#!/usr/bin/env python3
"""Guard exact per-instruction EIP tracing for the CRT SEH/PTD stack path."""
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
    "if start in (0x0053F384, 0x0053F3C9, 0x0053F3E0, 0x0053EFAC):"
)
EIP_EMIT = 'out.append(f"    c->eip = 0x{ins.address:08X}u;")'


def main() -> None:
    generated = MODULE.build()
    assert TARGETS in generated, "EH3/PTD EIP trace target set drifted"
    assert EIP_EMIT in generated, "per-instruction guest EIP emission missing"
    print("PASS: exact guest EIP tracing covers EH3 prolog/epilog/handler and CRT PTD initializer")


if __name__ == "__main__":
    main()
