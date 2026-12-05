#!/usr/bin/env python3
"""Bounded entry-rooted x86 control-flow probe for the exact Stronghold HD EXE.

This follows direct branches and direct calls using GNU objdump's instruction
boundaries. It is a reachability probe, not a complete CFG or function
boundary recovery: indirect branches, exception paths, jump-table semantics,
and any linear-disassembly mistakes remain unresolved.
"""
from __future__ import annotations

import argparse
import json
import re
import shutil
import subprocess
from collections import Counter, deque
from pathlib import Path
from typing import Any

from stronghold_hd_direct_call_inventory import (
    EXPECTED_SHA256,
    EXPECTED_SIZE,
    inspect_pe32,
    sha256_file,
)

_INSTRUCTION = re.compile(
    r"^\s*([0-9a-fA-F]+):\s+((?:[0-9a-fA-F]{2}\s+)+)"
    r"([A-Za-z][A-Za-z0-9.]*)\s*(.*?)\s*$"
)
_DIRECT_TARGET = re.compile(r"^(?:0x)?([0-9a-fA-F]+)(?:\s+<[^>]+>)?$")
_TERMINATORS = {
    "ret", "retf", "retn", "iret", "iretd", "int3", "ud2", "hlt",
    "sysenter", "sysexit",
}


def parse_instruction_map(disassembly: str, text_va: int,
                          text_size: int) -> dict[int, tuple[int, str, str]]:
    text_end = text_va + text_size
    instructions: dict[int, tuple[int, str, str]] = {}
    for line in disassembly.splitlines():
        match = _INSTRUCTION.match(line)
        if not match:
            continue
        address = int(match.group(1), 16)
        if not (text_va <= address < text_end):
            continue
        byte_count = len(match.group(2).split())
        instructions[address] = (
            byte_count, match.group(3).lower(), match.group(4).strip()
        )
    return instructions


def direct_target(operands: str) -> int | None:
    match = _DIRECT_TARGET.match(operands.strip())
    return int(match.group(1), 16) if match else None


def probe_reachable(instructions: dict[int, tuple[int, str, str]],
                    entry_point: int, text_va: int,
                    text_size: int) -> dict[str, Any]:
    text_end = text_va + text_size
    visited: set[int] = set()
    call_targets: Counter[int] = Counter()
    direct_jumps: Counter[int] = Counter()
    conditional_targets: Counter[int] = Counter()
    indirect_terminators = 0
    pending = deque([entry_point])

    while pending:
        pc = pending.popleft()
        while (text_va <= pc < text_end and pc in instructions
               and pc not in visited):
            length, mnemonic, operands = instructions[pc]
            visited.add(pc)
            next_pc = pc + length
            target = direct_target(operands)

            if mnemonic == "call":
                if target is not None and text_va <= target < text_end:
                    call_targets[target] += 1
                    if target in instructions and target not in visited:
                        pending.append(target)
                pc = next_pc
                continue

            if mnemonic == "jmp":
                if target is not None and text_va <= target < text_end:
                    direct_jumps[target] += 1
                    if target in instructions and target not in visited:
                        pending.append(target)
                else:
                    indirect_terminators += 1
                break

            if (mnemonic.startswith("j") or mnemonic.startswith("loop")
                    or mnemonic in {"jecxz", "jcxz", "xbegin"}):
                if target is not None and text_va <= target < text_end:
                    conditional_targets[target] += 1
                    if target in instructions and target not in visited:
                        pending.append(target)
                pc = next_pc
                continue

            if mnemonic in _TERMINATORS:
                break
            pc = next_pc

    def records(counter: Counter[int]) -> list[dict[str, Any]]:
        return [
            {"va": f"0x{address:08X}", "incoming_direct_edges": count}
            for address, count in sorted(counter.items())
        ]

    return {
        "reachable_instruction_count": len(visited),
        "reachable_direct_call_targets": {
            "unique_targets": len(call_targets),
            "edges": sum(call_targets.values()),
            "targets": records(call_targets),
        },
        "reachable_direct_jump_targets": {
            "unique_targets": len(direct_jumps),
            "edges": sum(direct_jumps.values()),
            "targets": records(direct_jumps),
        },
        "reachable_conditional_targets": {
            "unique_targets": len(conditional_targets),
            "edges": sum(conditional_targets.values()),
            "targets": records(conditional_targets),
        },
        "indirect_jump_terminators": indirect_terminators,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path, help="byte-exact Stronghold HD Stronghold.exe")
    parser.add_argument("--objdump", default="objdump")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    exe = args.exe.resolve()
    if not exe.is_file():
        parser.error(f"executable not found: {exe}")
    actual_size = exe.stat().st_size
    actual_hash = sha256_file(exe)
    if actual_size != EXPECTED_SIZE or actual_hash != EXPECTED_SHA256:
        raise SystemExit(
            "Refusing non-HD or unpinned input: "
            f"{actual_size} bytes, SHA-256 {actual_hash}"
        )
    objdump = shutil.which(args.objdump)
    if objdump is None:
        raise SystemExit(f"objdump not found: {args.objdump}")
    pe = inspect_pe32(exe)
    if pe["text_va"] != 0x00401000 or pe["text_size"] != 0x001507B6:
        raise SystemExit("Unexpected Stronghold HD executable .text layout")

    version = subprocess.run(
        [objdump, "--version"], check=True, capture_output=True, text=True
    ).stdout.splitlines()[0]
    disassembly = subprocess.run(
        [objdump, "-d", "-Mintel", "--section=.text", str(exe)],
        check=True, capture_output=True, text=True,
    ).stdout
    instructions = parse_instruction_map(
        disassembly, pe["text_va"], pe["text_size"]
    )
    result = probe_reachable(
        instructions, pe["entry_point_va"], pe["text_va"], pe["text_size"]
    )
    result.update({
        "input": {
            "filename": exe.name,
            "size_bytes": actual_size,
            "sha256": actual_hash,
            "entry_point_va": f"0x{pe['entry_point_va']:08X}",
            "text_va": f"0x{pe['text_va']:08X}",
            "text_size": pe["text_size"],
            "linear_instruction_records": len(instructions),
        },
        "tool": {
            "name": "GNU objdump",
            "version": version,
            "command": "-d -Mintel --section=.text",
            "method": "entry-rooted direct-control-flow traversal over linear disassembly",
        },
        "interpretation": {
            "status": "bounded-reachability-probe-only",
            "function_boundaries_verified": False,
            "cfg_completeness_claimed": False,
            "warning": (
                "Indirect control flow, exception dispatch, jump-table dataflow, "
                "and instruction-boundary ambiguities are unresolved. Call "
                "targets are candidates, not verified function starts."
            ),
        },
    })
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(
        f"Reachable instruction records: {result['reachable_instruction_count']:,}; "
        f"candidate call targets: {result['reachable_direct_call_targets']['unique_targets']:,}"
    )
    print(f"Output: {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
