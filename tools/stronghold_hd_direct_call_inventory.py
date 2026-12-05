#!/usr/bin/env python3
"""Inventory direct x86 control-flow targets in the exact archived Stronghold HD EXE.

This is a linear-disassembly evidence collector, not a recursive CFG recovery
or a function-boundary oracle. Its output must not be fed to a lifter as
verified function starts without independent boundary validation.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import subprocess
from collections import Counter
from pathlib import Path
from typing import Any

EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
EXPECTED_SIZE = 2_787_616
EXPECTED_IMAGE_BASE = 0x00400000
EXPECTED_TEXT_VA = 0x00401000
EXPECTED_TEXT_SIZE = 0x001507B6

_INSTRUCTION = re.compile(
    r"^\s*([0-9a-fA-F]+):\s+((?:[0-9a-fA-F]{2}\s+)+)"
    r"([A-Za-z][A-Za-z0-9.]*)\s*(.*?)\s*$"
)
_DIRECT_TARGET = re.compile(r"^(?:0x)?([0-9a-fA-F]+)(?:\s+<[^>]+>)?$")


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def inspect_pe32(path: Path) -> dict[str, int]:
    data = path.read_bytes()
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise ValueError("input is not a valid DOS/PE image")
    nt_offset = int.from_bytes(data[0x3C:0x40], "little")
    if nt_offset + 24 > len(data) or data[nt_offset:nt_offset + 4] != b"PE\0\0":
        raise ValueError("invalid PE signature or truncated COFF header")
    coff = nt_offset + 4
    machine = int.from_bytes(data[coff:coff + 2], "little")
    section_count = int.from_bytes(data[coff + 2:coff + 4], "little")
    optional_size = int.from_bytes(data[coff + 16:coff + 18], "little")
    optional = coff + 20
    if optional + optional_size > len(data) or optional_size < 96:
        raise ValueError("truncated PE32 optional header")
    if int.from_bytes(data[optional:optional + 2], "little") != 0x10B:
        raise ValueError("expected PE32 optional header")
    image_base = int.from_bytes(data[optional + 28:optional + 32], "little")
    entry_rva = int.from_bytes(data[optional + 16:optional + 20], "little")
    section_table = optional + optional_size
    sections: list[dict[str, int]] = []
    for index in range(section_count):
        offset = section_table + index * 40
        if offset + 40 > len(data):
            raise ValueError("truncated PE section table")
        name = data[offset:offset + 8].split(b"\0", 1)[0]
        if name == b".text":
            sections.append({
                "virtual_size": int.from_bytes(data[offset + 8:offset + 12], "little"),
                "virtual_address": int.from_bytes(data[offset + 12:offset + 16], "little"),
                "raw_size": int.from_bytes(data[offset + 16:offset + 20], "little"),
                "characteristics": int.from_bytes(data[offset + 36:offset + 40], "little"),
            })
    if machine != 0x14C or image_base != EXPECTED_IMAGE_BASE:
        raise ValueError("Stronghold HD executable architecture or ImageBase mismatch")
    if len(sections) != 1 or not (sections[0]["characteristics"] & 0x20000000):
        raise ValueError("expected one executable .text section")
    text = sections[0]
    return {
        "machine": machine,
        "image_base": image_base,
        "entry_point_va": image_base + entry_rva,
        "text_va": image_base + text["virtual_address"],
        "text_size": max(text["virtual_size"], text["raw_size"]),
    }


def parse_objdump(text: str, text_va: int, text_size: int) -> dict[str, Any]:
    text_end = text_va + text_size
    instruction_count = 0
    calls: Counter[int] = Counter()
    jumps: Counter[int] = Counter()
    conditional_branches: Counter[int] = Counter()

    for line in text.splitlines():
        match = _INSTRUCTION.match(line)
        if not match:
            continue
        address = int(match.group(1), 16)
        mnemonic = match.group(3).lower()
        operands = match.group(4).strip()
        if not (text_va <= address < text_end):
            continue
        instruction_count += 1
        target_match = _DIRECT_TARGET.match(operands)
        if not target_match:
            continue
        target = int(target_match.group(1), 16)
        if not (text_va <= target < text_end):
            continue
        if mnemonic == "call":
            calls[target] += 1
        elif mnemonic == "jmp":
            jumps[target] += 1
        elif mnemonic.startswith("j"):
            conditional_branches[target] += 1

    def records(counter: Counter[int]) -> list[dict[str, Any]]:
        return [
            {"va": f"0x{address:08X}", "incoming_direct_edges": count}
            for address, count in sorted(counter.items())
        ]

    return {
        "instruction_count": instruction_count,
        "direct_internal_calls": {
            "unique_targets": len(calls),
            "edges": sum(calls.values()),
            "targets": records(calls),
        },
        "direct_internal_jumps": {
            "unique_targets": len(jumps),
            "edges": sum(jumps.values()),
            "targets": records(jumps),
        },
        "conditional_branch_targets": {
            "unique_targets": len(conditional_branches),
            "edges": sum(conditional_branches.values()),
            "targets": records(conditional_branches),
        },
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path, help="byte-exact Stronghold HD Stronghold.exe")
    parser.add_argument("--objdump", default="objdump", help="GNU-compatible objdump executable")
    parser.add_argument("--output", type=Path, required=True, help="JSON output path")
    args = parser.parse_args()

    exe = args.exe.resolve()
    if not exe.is_file():
        parser.error(f"executable not found: {exe}")
    actual_size = exe.stat().st_size
    actual_hash = sha256_file(exe)
    if actual_size != EXPECTED_SIZE or actual_hash != EXPECTED_SHA256:
        raise SystemExit(
            "Refusing non-HD or unpinned input: "
            f"{actual_size} bytes, SHA-256 {actual_hash}; "
            f"expected {EXPECTED_SIZE} bytes, SHA-256 {EXPECTED_SHA256}"
        )
    objdump = shutil.which(args.objdump)
    if objdump is None:
        raise SystemExit(f"objdump not found: {args.objdump}")

    pe = inspect_pe32(exe)
    if pe["text_va"] != EXPECTED_TEXT_VA or pe["text_size"] != EXPECTED_TEXT_SIZE:
        raise SystemExit(
            "Unexpected Stronghold HD .text layout: "
            f"VA=0x{pe['text_va']:08X}, size=0x{pe['text_size']:X}"
        )
    version = subprocess.run(
        [objdump, "--version"], check=True, capture_output=True, text=True
    ).stdout.splitlines()[0]
    disassembly = subprocess.run(
        [objdump, "-d", "-Mintel", "--section=.text", str(exe)],
        check=True, capture_output=True, text=True,
    ).stdout
    result = parse_objdump(disassembly, pe["text_va"], pe["text_size"])
    result.update({
        "input": {
            "filename": exe.name,
            "size_bytes": actual_size,
            "sha256": actual_hash,
            "pe32_machine": f"0x{pe['machine']:04X}",
            "image_base": f"0x{pe['image_base']:08X}",
            "entry_point_va": f"0x{pe['entry_point_va']:08X}",
            "text_va": f"0x{pe['text_va']:08X}",
            "text_size": pe["text_size"],
        },
        "tool": {
            "name": "GNU objdump",
            "version": version,
            "command": "-d -Mintel --section=.text",
            "method": "linear sweep of executable .text section",
        },
        "interpretation": {
            "status": "control-flow-target-inventory-only",
            "function_boundaries_verified": False,
            "cfg_completeness_claimed": False,
            "warning": (
                "Linear disassembly can decode embedded data as instructions. "
                "Direct targets are candidate roots only; validate reachability "
                "and instruction boundaries before seeding a lifter."
            ),
        },
    })
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(
        "Stronghold HD direct-control-flow inventory: "
        f"{result['instruction_count']:,} decoded instructions; "
        f"{result['direct_internal_calls']['unique_targets']:,} unique internal call targets"
    )
    print(f"Output: {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
