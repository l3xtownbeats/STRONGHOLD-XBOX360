#!/usr/bin/env python3
"""Resolve only provable x86 indirect CALL targets from constant local dataflow.

This is intentionally fail-closed: dynamic objects/vtables/callbacks remain
unresolved. A target is promoted only when its address is provably a catalog
start/alias and lies in the PE .text image.
"""
from __future__ import annotations

import argparse
import json
import re
from collections import Counter
from pathlib import Path

import pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_32, CS_OP_IMM, CS_OP_MEM, CS_OP_REG

IMAGE_LO = 0x00401000
IMAGE_HI = 0x00552000
REGS = {"eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp"}
CALLER_SAVED = {"eax", "ecx", "edx"}


def parse_imm(text: str) -> int | None:
    text = text.strip()
    m = re.fullmatch(r"(?:0x)?([0-9A-Fa-f]+)", text)
    return int(m.group(1), 16) if m else None


def image_ptr(pe: pefile.PE, va: int) -> int | None:
    try:
        raw = pe.get_data(va - pe.OPTIONAL_HEADER.ImageBase, 4)
    except Exception:
        return None
    if len(raw) != 4:
        return None
    return int.from_bytes(raw, "little")


def import_slot_map(pe: pefile.PE) -> dict[int, dict[str, str]]:
    """Map exact PE32 FirstThunk VAs to their import identities.

    These are HLE/bundled-import dispatches, not guest .text function roots.
    The separate live-import audit runs before this resolver in Full Closure.
    """
    pe.parse_data_directories(
        directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"]]
    )
    image_base = int(pe.OPTIONAL_HEADER.ImageBase)
    image_size = int(pe.OPTIONAL_HEADER.SizeOfImage)
    result: dict[int, dict[str, str]] = {}
    for descriptor in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
        module_raw = getattr(descriptor, "dll", b"")
        module = (
            module_raw.decode("ascii", "strict")
            if isinstance(module_raw, bytes)
            else str(module_raw)
        ).lower()
        first_thunk = int(descriptor.struct.FirstThunk)
        if not module or first_thunk == 0:
            raise ValueError("invalid PE32 import descriptor / FirstThunk")
        for index, entry in enumerate(descriptor.imports):
            slot_va = image_base + first_thunk + index * 4
            if not image_base <= slot_va < image_base + image_size:
                raise ValueError(f"IAT slot outside PE image: 0x{slot_va:08X}")
            reported = int(entry.address)
            reported_va = reported if reported >= image_base else image_base + reported
            if reported_va != slot_va:
                raise ValueError(
                    f"pefile IAT slot mismatch: computed=0x{slot_va:08X} "
                    f"reported=0x{reported_va:08X}"
                )
            name_raw = getattr(entry, "name", None)
            ordinal = getattr(entry, "ordinal", None)
            if name_raw:
                symbol = name_raw.decode("ascii", "strict")
            elif ordinal is not None:
                symbol = f"#{int(ordinal)}"
            else:
                raise ValueError(f"unnamed PE32 import at IAT 0x{slot_va:08X}")
            if slot_va in result:
                raise ValueError(f"duplicate IAT slot 0x{slot_va:08X}")
            result[slot_va] = {"module": module, "symbol": symbol}
    return result


def in_text(va: int) -> bool:
    return IMAGE_LO <= va < IMAGE_HI


def eff_addr(insn, consts: dict[str, int], op=None) -> int | None:
    if op is None:
        if not insn.operands:
            return None
        op = insn.operands[0]
    if op.type != CS_OP_MEM:
        return None
    mem = op.mem
    value = mem.disp & 0xFFFFFFFF
    if mem.base:
        base = insn.reg_name(mem.base)
        if base not in consts:
            return None
        value = (value + consts[base]) & 0xFFFFFFFF
    if mem.index:
        index = insn.reg_name(mem.index)
        if index not in consts:
            return None
        value = (value + consts[index] * mem.scale) & 0xFFFFFFFF
    return value


def source_constant(pe: pefile.PE, insn, src_op, consts: dict[str, int]) -> int | None:
    if src_op.type == CS_OP_IMM:
        return src_op.imm & 0xFFFFFFFF
    if src_op.type == CS_OP_REG:
        return consts.get(insn.reg_name(src_op.reg))
    if src_op.type == CS_OP_MEM:
        addr = eff_addr(insn, consts, src_op)
        if addr is None:
            return None
        value = image_ptr(pe, addr)
        return value if value is not None else None
    return None


def disassemble_function(pe: pefile.PE, row: dict, md: Cs):
    start = int(row["address"])
    end = int(row["end"])
    raw = pe.get_data(start - pe.OPTIONAL_HEADER.ImageBase, end - start)
    return list(md.disasm(raw, start))


def resolve_function(
    pe: pefile.PE,
    row: dict,
    by_va: dict[int, dict],
    md: Cs,
    import_slots: dict[int, dict[str, str]] | None = None,
):
    consts: dict[str, int] = {}
    # Track only exact MOV loads/copies from verified PE IAT slots. This is
    # provenance, not a guessed target address; the HLE import audit binds the
    # corresponding module/symbol before this resolver runs.
    iat_provenance: dict[str, int] = {}
    import_slots = import_slots or {}
    resolved = []
    unresolved = []
    direct_calls = []
    import_calls = []
    for insn in disassemble_function(pe, row, md):
        m = insn.mnemonic.lower()
        ops = insn.operands

        if m == "call" and ops:
            op = ops[0]
            # Direct CALL rel32/imm targets are already traversed by the
            # bounded direct-call closure. Do not misreport them as unresolved
            # indirect calls merely because their operand is not REG or MEM.
            if op.type == CS_OP_IMM:
                target = op.imm & 0xFFFFFFFF
                direct_calls.append({
                    "caller_va": f"0x{int(row['address']):08X}",
                    "site_va": f"0x{insn.address:08X}",
                    "operand": insn.op_str,
                    "target_va": f"0x{target:08X}",
                    "target_in_text": in_text(target),
                    "target_in_catalog": target in by_va,
                })
                for reg in CALLER_SAVED:
                    consts.pop(reg, None)
                    iat_provenance.pop(reg, None)
                continue
            iat_slot = None
            if op.type == CS_OP_REG:
                iat_slot = iat_provenance.get(insn.reg_name(op.reg))
            elif op.type == CS_OP_MEM:
                effective_address = eff_addr(insn, consts)
                if effective_address is not None and effective_address in import_slots:
                    iat_slot = effective_address
            if iat_slot is not None:
                identity = import_slots[iat_slot]
                import_calls.append({
                    "caller_va": f"0x{int(row['address']):08X}",
                    "site_va": f"0x{insn.address:08X}",
                    "operand": insn.op_str,
                    "iat_va": f"0x{iat_slot:08X}",
                    "module": identity["module"],
                    "symbol": identity["symbol"],
                    "kind": "VERIFIED_PE32_IAT_IMPORT",
                })
                for reg in CALLER_SAVED:
                    consts.pop(reg, None)
                    iat_provenance.pop(reg, None)
                continue
            target = None
            shape = None
            if op.type == CS_OP_REG:
                target = consts.get(insn.reg_name(op.reg))
                shape = "call_reg_constant"
            elif op.type == CS_OP_MEM:
                addr = eff_addr(insn, consts)
                if addr is not None:
                    value = image_ptr(pe, addr)
                    if value is not None:
                        target = value
                shape = "call_mem_constant_address"
            if target is not None and in_text(target) and target in by_va:
                resolved.append({
                    "caller_va": f"0x{int(row['address']):08X}",
                    "site_va": f"0x{insn.address:08X}",
                    "operand": insn.op_str,
                    "shape": shape,
                    "target_va": f"0x{target:08X}",
                })
            else:
                unresolved.append({
                    "caller_va": f"0x{int(row['address']):08X}",
                    "site_va": f"0x{insn.address:08X}",
                    "operand": insn.op_str,
                    "shape": shape or "other",
                    "static_target": None if target is None else f"0x{target:08X}",
                })
            for reg in CALLER_SAVED:
                consts.pop(reg, None)
                iat_provenance.pop(reg, None)
            continue

        if m in {"ret", "retf", "iret", "iretd", "jmp"}:
            consts.clear()
            iat_provenance.clear()
            if m == "jmp":
                break
            continue

        if m.startswith("j") or m.startswith("loop") or m in {"jecxz", "jcxz"}:
            # A conditional split makes forward constant propagation unsound.
            consts.clear()
            iat_provenance.clear()
            continue

        if m == "mov" and len(ops) == 2 and ops[0].type == CS_OP_REG:
            dst = insn.reg_name(ops[0].reg)
            src = ops[1]
            # Resolve the source using the pre-instruction register state:
            # MOV may overwrite its own base register (e.g. MOV EAX,[EAX+..]).
            source_va = eff_addr(insn, consts, src) if src.type == CS_OP_MEM else None
            value = source_constant(pe, insn, src, consts)
            inherited_iat_slot = None
            if src.type == CS_OP_REG:
                inherited_iat_slot = iat_provenance.get(insn.reg_name(src.reg))
            elif source_va is not None and source_va in import_slots:
                inherited_iat_slot = source_va
            if value is None:
                consts.pop(dst, None)
            else:
                consts[dst] = value
            if inherited_iat_slot is None:
                iat_provenance.pop(dst, None)
            else:
                iat_provenance[dst] = inherited_iat_slot
            continue

        if m == "lea" and len(ops) == 2 and ops[0].type == CS_OP_REG:
            dst = insn.reg_name(ops[0].reg)
            addr = eff_addr(insn, consts, ops[1])
            if addr is None:
                consts.pop(dst, None)
            else:
                consts[dst] = addr
            iat_provenance.pop(dst, None)
            continue

        if m in {"add", "sub"} and len(ops) == 2 and ops[0].type == CS_OP_REG:
            dst = insn.reg_name(ops[0].reg)
            rhs = source_constant(pe, insn, ops[1], consts)
            if dst in consts and rhs is not None and ops[1].type in {CS_OP_IMM}:
                consts[dst] = (consts[dst] + rhs) & 0xFFFFFFFF if m == "add" else (consts[dst] - rhs) & 0xFFFFFFFF
            else:
                consts.pop(dst, None)
            iat_provenance.pop(dst, None)
            continue

        if m == "xor" and len(ops) == 2 and all(o.type == CS_OP_REG for o in ops):
            left = insn.reg_name(ops[0].reg)
            right = insn.reg_name(ops[1].reg)
            if left == right:
                consts[left] = 0
            else:
                consts.pop(left, None)
            iat_provenance.pop(left, None)
            continue

        if ops and ops[0].type == CS_OP_REG:
            dst = insn.reg_name(ops[0].reg)
            consts.pop(dst, None)
            iat_provenance.pop(dst, None)

    return resolved, unresolved, direct_calls, import_calls


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("exe", type=Path)
    ap.add_argument("catalog", type=Path)
    ap.add_argument("--output", type=Path, required=True)
    args = ap.parse_args()

    pe = pefile.PE(str(args.exe), fast_load=True)
    catalog = json.loads(args.catalog.read_text(encoding="utf-8"))
    rows = catalog["functions"]
    by_va = {int(row["address"]): row for row in rows if row.get("entry_kind") in {"start", "alias"}}
    import_slots = import_slot_map(pe)
    md = Cs(CS_ARCH_X86, CS_MODE_32)
    md.detail = True

    resolved, unresolved, direct_calls, import_calls = [], [], [], []
    for row in rows:
        try:
            r, u, d, i = resolve_function(pe, row, by_va, md, import_slots)
        except Exception as exc:
            unresolved.append({"caller_va": f"0x{int(row['address']):08X}", "error": f"{type(exc).__name__}: {exc}"})
            continue
        resolved.extend(r)
        unresolved.extend(u)
        direct_calls.extend(d)
        import_calls.extend(i)

    unique = {}
    for item in resolved:
        key = (item["site_va"], item["target_va"])
        unique[key] = item
    resolved = list(unique.values())

    # CFG aliases can expose the same physical CALL instruction more than once.
    # Count direct sites once, preserving one exact operand/target record.
    unique_direct = {}
    for item in direct_calls:
        key = (item["site_va"], item["target_va"])
        unique_direct[key] = item
    direct_calls = sorted(
        unique_direct.values(),
        key=lambda x: (x["site_va"], x["target_va"]),
    )
    direct_text_missing = [
        item for item in direct_calls
        if item["target_in_text"] and not item["target_in_catalog"]
    ]
    unique_import_calls = {
        (item["site_va"], item["iat_va"]): item for item in import_calls
    }
    import_calls = sorted(
        unique_import_calls.values(),
        key=lambda x: (x["site_va"], x["iat_va"]),
    )
    import_symbol_counts = Counter(
        f"{item['module']}!{item['symbol']}" for item in import_calls
    )
    target_counts = Counter(item["target_va"] for item in resolved)
    shape_counts = Counter(item["shape"] for item in resolved)
    unresolved_shape_counts = Counter(item.get("shape", "error") for item in unresolved)
    report = {
        "source_sha256": __import__("hashlib").sha256(args.exe.read_bytes()).hexdigest(),
        "catalog_rows": len(rows),
        "verified_iat_import_call_sites": len(import_calls),
        "verified_iat_import_symbols_reached": len(import_symbol_counts),
        "verified_iat_import_symbol_counts": dict(sorted(import_symbol_counts.items())),
        "verified_iat_import_calls": import_calls,
        "direct_call_sites": len(direct_calls),
        "direct_call_unique_targets": len({item["target_va"] for item in direct_calls}),
        "direct_call_text_targets_missing_from_catalog": len(direct_text_missing),
        "direct_call_records": direct_calls[:200],
        "direct_call_missing_catalog_examples": direct_text_missing[:100],
        "resolved_sites": len(resolved),
        "resolved_unique_targets": len(target_counts),
        "resolved_shape_counts": dict(shape_counts),
        "unresolved_sites": len(unresolved),
        "unresolved_shape_counts": dict(unresolved_shape_counts),
        "resolved_targets": sorted(target_counts),
        "resolved_records": sorted(resolved, key=lambda x: (x["site_va"], x["target_va"])),
        "unresolved_examples": unresolved[:200],
        "status": "STATIC_CONSTANT_PROOF_ONLY",
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: report[k] for k in ["verified_iat_import_call_sites","verified_iat_import_symbols_reached","resolved_sites","resolved_unique_targets","resolved_shape_counts","unresolved_sites","unresolved_shape_counts","status"]}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())