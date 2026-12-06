#!/usr/bin/env python3
"""Static IAT xref audit for selected imports in the locked Stronghold HD PE32."""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Iterable

LOCKED_STRONGHOLD_SHA256 = (
    "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
)
TARGET_IMPORTS = (("KERNEL32.dll", "RaiseException"), ("KERNEL32.dll", "RtlUnwind"))
_IMAGE_BASE_RE = re.compile(r"^\s*ImageBase\s+([0-9a-fA-F]+)\s*$", re.MULTILINE)
_DLL_RE = re.compile(r"^\s*DLL Name:\s*(\S+)\s*$", re.MULTILINE)
_IAT_ROW_RE = re.compile(r"^\s*([0-9a-fA-F]{8})\s+(.+?)\s*$")
_DISASM_LINE_RE = re.compile(r"^\s*([0-9a-fA-F]+):\s*(.*)$")
_DS_REFERENCE_RE = re.compile(r"\bds:\s*0x([0-9a-fA-F]+)", re.IGNORECASE)
_DIRECT_CALL_RE = re.compile(r"\bcall\s+0x([0-9a-fA-F]+)\b", re.IGNORECASE)


@dataclass(frozen=True)
class ImportSlot:
    module: str
    name: str
    iat_rva: int
    iat_va: int


@dataclass(frozen=True)
class IatReference:
    address: int
    mnemonic: str
    instruction: str
    reference_kind: str


def parse_import_table(text: str) -> tuple[int, list[ImportSlot]]:
    """Parse GNU objdump -p import rows into absolute guest IAT addresses."""
    image_match = _IMAGE_BASE_RE.search(text)
    if image_match is None:
        raise ValueError("objdump output does not contain an ImageBase field")
    image_base = int(image_match.group(1), 16)
    current_module: str | None = None
    slots: list[ImportSlot] = []
    for line in text.splitlines():
        dll_match = _DLL_RE.match(line)
        if dll_match:
            current_module = dll_match.group(1)
            continue
        if current_module is None:
            continue
        row_match = _IAT_ROW_RE.match(line)
        if row_match is None:
            continue
        iat_rva = int(row_match.group(1), 16)
        tail = row_match.group(2).split()
        if len(tail) >= 2 and re.fullmatch(r"[0-9a-fA-F]{8}", tail[0]):
            continue
        if len(tail) < 3:
            continue
        member_name = tail[2]
        if member_name.lower() == "<none>":
            continue
        iat_va = image_base + iat_rva
        if iat_va > 0xFFFFFFFF:
            raise ValueError(
                f"IAT address overflows PE32: {current_module}!{member_name}"
            )
        slots.append(ImportSlot(current_module, member_name, iat_rva, iat_va))
    return image_base, slots


def classify_reference(mnemonic: str) -> str:
    mnemonic = mnemonic.lower()
    if mnemonic == "call":
        return "indirect_call_through_iat"
    if mnemonic == "jmp":
        return "tail_jump_through_iat"
    return "function_pointer_or_other_iat_load"


def parse_iat_references(disassembly: str, iat_va: int) -> list[IatReference]:
    """Find memory operands that explicitly reference one absolute IAT VA."""
    references: list[IatReference] = []
    for line in disassembly.splitlines():
        line_match = _DISASM_LINE_RE.match(line)
        if line_match is None:
            continue
        address = int(line_match.group(1), 16)
        instruction = line_match.group(2).split("\t")[-1].strip()
        if not instruction:
            continue
        mnemonic = instruction.split(None, 1)[0]
        for reference_match in _DS_REFERENCE_RE.finditer(instruction):
            if int(reference_match.group(1), 16) == iat_va:
                references.append(
                    IatReference(
                        address, mnemonic, instruction,
                        classify_reference(mnemonic),
                    )
                )
    return references


def parse_direct_callers(
    disassembly: str, guest_target_va: int
) -> list[IatReference]:
    """Find direct CALL instructions to a verified import thunk address."""
    callers: list[IatReference] = []
    for line in disassembly.splitlines():
        line_match = _DISASM_LINE_RE.match(line)
        if line_match is None:
            continue
        address = int(line_match.group(1), 16)
        instruction = line_match.group(2).split("\t")[-1].strip()
        if not instruction:
            continue
        mnemonic = instruction.split(None, 1)[0]
        if mnemonic.lower() != "call":
            continue
        for target_match in _DIRECT_CALL_RE.finditer(instruction):
            if int(target_match.group(1), 16) == guest_target_va:
                callers.append(
                    IatReference(
                        address, mnemonic, instruction,
                        "direct_call_to_import_thunk",
                    )
                )
    return callers


def parse_instruction_context(
    disassembly: str, target_addresses: Iterable[int], radius: int = 6
) -> list[dict[str, object]]:
    """Return bounded instruction windows around verified IAT/thunk xrefs."""
    if radius < 0 or radius > 32:
        raise ValueError("instruction context radius must be between 0 and 32")
    instructions: list[dict[str, object]] = []
    for line in disassembly.splitlines():
        line_match = _DISASM_LINE_RE.match(line)
        if line_match is None:
            continue
        instruction = line_match.group(2).split("\t")[-1].strip()
        if not instruction:
            continue
        instructions.append({
            "address": int(line_match.group(1), 16),
            "instruction": instruction,
        })

    windows: list[dict[str, object]] = []
    for target in sorted(set(target_addresses)):
        indexes = [
            index for index, item in enumerate(instructions)
            if item["address"] == target
        ]
        for index in indexes:
            start = max(0, index - radius)
            end = min(len(instructions), index + radius + 1)
            windows.append({
                "site_address": f"0x{target:08X}",
                "instructions": [
                    item | {"is_site": item["address"] == target}
                    | {"address": f"0x{item['address']:08X}"}
                    for item in instructions[start:end]
                ],
            })
    return windows


def audit_imports(
    import_text: str,
    disassembly: str,
    requested: Iterable[tuple[str, str]] = TARGET_IMPORTS,
    input_sha256: str | None = None,
) -> dict[str, object]:
    image_base, slots = parse_import_table(import_text)
    output: list[dict[str, object]] = []
    for module, name in requested:
        matches = [
            slot for slot in slots
            if slot.module.lower() == module.lower() and slot.name == name
        ]
        if len(matches) != 1:
            raise ValueError(
                "expected exactly one import slot for "
                f"{module}!{name}; found {len(matches)}"
            )
        slot = matches[0]
        references = parse_iat_references(disassembly, slot.iat_va)
        if not references:
            raise ValueError(f"no static IAT reference found for {module}!{name}")
        thunk_callers: list[IatReference] = []
        for reference in references:
            if reference.reference_kind == "tail_jump_through_iat":
                thunk_callers.extend(
                    parse_direct_callers(disassembly, reference.address)
                )
        output.append(
            {
                "module": slot.module,
                "name": slot.name,
                "iat_rva": f"0x{slot.iat_rva:08X}",
                "iat_va": f"0x{slot.iat_va:08X}",
                "iat_reference_count": len(references),
                "iat_references": [
                    asdict(item) | {"address": f"0x{item.address:08X}"}
                    for item in references
                ],
                "thunk_direct_call_count": len(thunk_callers),
                "thunk_direct_callers": [
                    asdict(item) | {"address": f"0x{item.address:08X}"}
                    for item in thunk_callers
                ],
            }
        )
    context_addresses = [
        int(site["address"], 16)
        for item in output
        for site in (
            item["iat_references"] + item["thunk_direct_callers"]
        )
    ]
    return {
        "image_base": f"0x{image_base:08X}",
        "instruction_contexts": parse_instruction_context(
            disassembly, context_addresses, radius=6
        ),
        "input_sha256": input_sha256,
        "fs_zero_reference_instruction_count": len(
            re.findall(r"\bfs:0x0\b", disassembly, re.IGNORECASE)
        ),
        "analysis": (
            "static objdump IAT xrefs; not dynamic call coverage or API semantics"
        ),
        "imports": output,
    }


def verify_locked_input(
    executable: Path,
    expected_sha256: str = LOCKED_STRONGHOLD_SHA256,
) -> str:
    """Return SHA-256 only when the supplied EXE matches the source lock."""
    if not executable.is_file():
        raise FileNotFoundError(f"input file does not exist: {executable}")
    digest = hashlib.sha256(executable.read_bytes()).hexdigest()
    if digest != expected_sha256:
        raise ValueError(
            "Stronghold.exe SHA-256 mismatch: "
            f"expected {expected_sha256}, got {digest}"
        )
    return digest


def run_objdump(executable: Path, objdump: str) -> tuple[str, str]:
    commands = (
        [objdump, "-p", str(executable)],
        [objdump, "-d", "-Mintel", str(executable)],
    )
    outputs: list[str] = []
    for command in commands:
        try:
            result = subprocess.run(command, check=True, capture_output=True, text=True)
        except FileNotFoundError as error:
            raise RuntimeError(f"objdump executable not found: {objdump}") from error
        except subprocess.CalledProcessError as error:
            stderr = error.stderr.strip() if error.stderr else str(error)
            raise RuntimeError(f"objdump failed: {stderr}") from error
        outputs.append(result.stdout)
    return outputs[0], outputs[1]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "executable", type=Path, help="extracted Stronghold.exe (not an archive)"
    )
    parser.add_argument("--objdump", default="objdump", help="GNU objdump executable")
    parser.add_argument("--output", type=Path, help="write JSON report to this path")
    args = parser.parse_args(argv)
    try:
        digest = verify_locked_input(args.executable)
        import_text, disassembly = run_objdump(args.executable, args.objdump)
        report = audit_imports(import_text, disassembly, input_sha256=digest)
    except (FileNotFoundError, RuntimeError, ValueError) as error:
        print(f"ERROR: {error}", file=sys.stderr)
        return 2
    report_text = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(report_text, encoding="utf-8")
    else:
        sys.stdout.write(report_text)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
