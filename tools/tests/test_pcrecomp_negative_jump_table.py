#!/usr/bin/env python3
"""Regression tests for backward-indexed x86 jump tables in the PE lifter."""
from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "third_party/pcrecomp/tools/lift"))

import lift32_cpu_xenon as lifter_module  # noqa: E402


def main() -> int:
    image: dict[int, int] = {}

    def write_bytes(address: int, data: bytes) -> None:
        for offset, value in enumerate(data):
            image[address + offset] = value

    def write_u32(address: int, value: int) -> None:
        write_bytes(address, value.to_bytes(4, "little"))

    def read_va(address: int, size: int) -> bytes:
        return bytes(image.get(address + offset, 0) for offset in range(size))

    # Exact four-target layout recovered from Stronghold.exe at 0x00536B04.
    # The jump instruction indexes relative to 0x00536B14 with ECX=-4..-1.
    base = 0x00536B14
    targets = [0x00536B14, 0x00536B1C, 0x00536B28, 0x00536B3C]
    for index, target in enumerate(targets):
        write_u32(base - 16 + index * 4, target)
    write_bytes(base, bytes((0x8B, 0x45, 0x08, 0x5E)))
    write_bytes(base - 20, bytes((0x53, 0x00, 0x8B, 0xFF)))

    generated_source = (
        ROOT / "third_party/pcrecomp/tools/lift/lift32_cpu_xenon.py"
    ).read_text(encoding="utf-8")
    assert "tgts = self.resolve_jumptable(d, insn_addrs)" in generated_source
    assert "def resolve_jumptable(self, table_va, valid_targets=None):" in generated_source

    lifter = lifter_module.Lifter("synthetic.exe", 0x00200000, read_va)
    recovered = lifter.resolve_jumptable(base, set(targets))
    assert recovered == targets, (recovered, targets)

    # Existing forward-indexed jump tables retain their original behavior.
    forward_base = 0x00550000
    forward_targets = [0x00401000, 0x00402000]
    for index, target in enumerate(forward_targets):
        write_u32(forward_base + index * 4, target)
    write_u32(forward_base + 8, 0xFFFFFFFF)
    assert lifter.resolve_jumptable(forward_base, set()) == forward_targets

    # A single coincidental backward code pointer is insufficient evidence.
    false_base = 0x00551000
    write_u32(false_base - 4, 0x00401000)
    write_u32(false_base - 8, 0xFFFFFFFF)
    assert lifter.resolve_jumptable(
        false_base, {false_base, 0x00401000}
    ) == []

    print("PCRECOMP_NEGATIVE_INDEX_JUMPTABLE=PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
