#!/usr/bin/env python3
"""Guard recovery of intra-function jump-table targets missed by linear sweep."""
from __future__ import annotations

import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PATCH = ROOT / "tools/patch_pcrecomp_lifter_for_xenon.py"
SPEC = importlib.util.spec_from_file_location("pcrecomp_xenon_patch", PATCH)
assert SPEC is not None and SPEC.loader is not None
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


def main() -> None:
    generated = MODULE.build()

    # A target that lies inside a function but is not a linear-sweep instruction
    # boundary must be decoded as a local block, not sent to top-level dispatch.
    required = (
        "recovered_blocks = {}",
        "recovered_instruction_starts = set()",
        "def queue_internal_block(target):",
        "block_bytes = self.read_va(block_start, end - block_start)",
        "for block_ins in self.md.disasm(block_bytes, block_start):",
        "self.jumptables[block_ins.address] = targets",
        "labels.add(block_start)",
        'out.append(f"L_{block_start:08X}:")',
        "fallthrough = recovered_fallthrough.get(block_start)",
        "ins_text = ins.mnemonic",
        "block_ins_text = block_ins.mnemonic",
        'out.append(f"    goto L_{fallthrough:08X};")',
    )
    missing = [needle for needle in required if needle not in generated]
    assert not missing, f"internal jump-table recovery missing: {missing}"

    # Preserve bounded fail-closed behavior and ordinary function boundaries.
    assert "internal block recovery limit exceeded" in generated
    assert "internal instruction recovery limit exceeded" in generated
    assert "internal block falls out of function" in generated
    assert "if (mnemonic.startswith(\"j\")" in generated
    assert 'if mnemonic == "jmp":' in generated

    # Recovered targets are emitted as local labels, while the existing
    # unresolved/external branch path remains available for genuine externals.
    assert "dispatch_jmp(c, _jt); return; }" in generated
    assert "goto L_{fallthrough:08X};" in generated
    print("PASS: internal jump-table targets are recovered as local labels")


if __name__ == "__main__":
    main()
