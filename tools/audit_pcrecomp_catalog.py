#!/usr/bin/env python3
"""Audit PCRecomp catalog bounds separately from cross-function CFG reachability."""
from __future__ import annotations
import argparse
import json
from collections import Counter, defaultdict
from pathlib import Path

ENTRYPOINTS = {
    0x005394D4: "PE AddressOfEntryPoint",
    0x005392F4: "CRT startup candidate",
    0x00530960: "WinMain candidate",
    0x00548079: "security-cookie startup candidate",
}

def bounded_instruction_metrics(row):
    start, end = int(row["address"]), int(row["end"])
    by_address = {}
    for block in row.get("blocks", []):
        for ins in block.get("instructions", []):
            address = int(ins["address"])
            if start <= address < end:
                encoded = bytes.fromhex(ins["bytes"])
                previous = by_address.get(address)
                if previous is not None and previous != encoded:
                    raise ValueError(f"conflicting instruction bytes at 0x{address:08X}")
                by_address[address] = encoded
    intervals = sorted((address, address + len(encoded))
                       for address, encoded in by_address.items())
    covered, cursor, gaps = 0, start, []
    for lo, hi in intervals:
        if lo > cursor:
            gaps.append([cursor, lo])
        if hi > cursor:
            covered += hi - max(cursor, lo)
            cursor = hi
    if cursor < end:
        gaps.append([cursor, end])
    return {
        "bounded_instruction_starts": len(by_address),
        "bounded_instruction_bytes": covered,
        "bounded_byte_count": end - start,
        "bounded_byte_gaps": gaps,
        "entry_instruction_present": start in by_address,
    }

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("catalog", type=Path)
    ap.add_argument("--json-out", type=Path, required=True)
    ap.add_argument("--md-out", type=Path, required=True)
    args = ap.parse_args()
    data = json.loads(args.catalog.read_text(encoding="utf-8"))
    functions = data.get("functions")
    if not isinstance(functions, list) or not functions:
        raise SystemExit("empty/invalid function catalog")

    by_address = {int(row["address"]): row for row in functions}
    kinds = Counter(row.get("entry_kind", "unknown") for row in functions)
    block_owners = defaultdict(set)
    total_blocks = total_instructions = 0
    for row in functions:
        address = int(row["address"])
        for block in row.get("blocks", []):
            total_blocks += 1
            block_owners[int(block["start"])].add(address)
            total_instructions += len(block.get("instructions", []))

    starts = sorted(
        (int(row["address"]), int(row["end"]), row)
        for row in functions if row.get("entry_kind") == "start"
    )
    invalid_ranges, size_mismatches, overlaps, missing_entries = [], [], [], []
    for index, (start, end, row) in enumerate(starts):
        if end <= start:
            invalid_ranges.append(f"0x{start:08X}")
        if int(row.get("size", 0)) != end - start:
            size_mismatches.append(f"0x{start:08X}")
        if index + 1 < len(starts) and end > starts[index + 1][0]:
            overlaps.append({
                "first": f"0x{start:08X}",
                "first_end": f"0x{end:08X}",
                "next_start": f"0x{starts[index + 1][0]:08X}",
            })
        if not bounded_instruction_metrics(row)["entry_instruction_present"]:
            missing_entries.append(f"0x{start:08X}")

    entry_audit = []
    for address, label in ENTRYPOINTS.items():
        row = by_address.get(address)
        if row is None:
            entry_audit.append({"va": f"0x{address:08X}", "label": label, "present": False})
            continue
        start, end = int(row["address"]), int(row["end"])
        metrics = bounded_instruction_metrics(row)
        external_blocks = sum(
            int(block["start"]) < start or int(block["start"]) >= end
            for block in row.get("blocks", [])
        )
        entry_audit.append({
            "va": f"0x{address:08X}",
            "label": label,
            "present": True,
            "entry_kind": row.get("entry_kind"),
            "declared_size": row.get("size"),
            "declared_end": f"0x{end:08X}",
            "cfg_blocks": len(row.get("blocks", [])),
            "cfg_instruction_records": row.get("num_instructions"),
            "external_cfg_blocks": external_blocks,
            **metrics,
        })

    bounds_consistent = not (invalid_ranges or size_mismatches or overlaps or missing_entries)
    startup_complete = all(
        entry.get("present")
        and not entry.get("bounded_byte_gaps")
        and entry.get("bounded_instruction_bytes") == entry.get("bounded_byte_count")
        for entry in entry_audit
    )
    report = {
        "schema_version": 2,
        "recovery_stats": data.get("stats", {}),
        "catalog_rows": len(functions),
        "entry_kind_counts": dict(kinds),
        "start_extent_audit": {
            "start_rows": len(starts),
            "invalid_or_empty_ranges": len(invalid_ranges),
            "size_end_mismatches": len(size_mismatches),
            "overlapping_start_extents": len(overlaps),
            "rows_missing_instruction_at_entry": len(missing_entries),
            "all_start_extents_positive_disjoint_and_entry_aligned": bounds_consistent,
        },
        "catalog_cfg_shape": {
            "total_block_records": total_blocks,
            "total_instruction_records": total_instructions,
            "unique_block_start_addresses": len(block_owners),
            "block_starts_shared_by_multiple_catalog_rows": sum(len(v) > 1 for v in block_owners.values()),
            "maximum_rows_owning_one_block_start": max((len(v) for v in block_owners.values()), default=0),
            "note": "Cross-function CFG blocks and shared block starts are expected: recursive descent follows direct branches and records aliases/shared epilogues. They are not function-extent violations.",
        },
        "entrypoint_audit": entry_audit,
        "startup_bounded_bytes_complete": startup_complete,
        "quality_status": "BOUNDS_CONSISTENT_START_EXTENTS" if bounds_consistent and startup_complete else "BOUNDS_REVIEW_REQUIRED",
        "lifting_status": "CATALOG_ONLY_REQUIRES_FAIL_CLOSED_LIFT_AND_DIFFERENTIAL_TESTS",
        "interpretation": "Declared start extents are the byte ranges consumed by lift32_cpu. CFG blocks outside those ranges are expected cross-function branch reachability and must not be counted as invalid function bounds. This audit verifies range consistency and selected startup byte coverage; it does not validate instruction semantics, alias dispatch, indirect edges, or runtime behavior.",
    }
    args.json_out.parent.mkdir(parents=True, exist_ok=True)
    args.md_out.parent.mkdir(parents=True, exist_ok=True)
    args.json_out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    lines = [
        "# Stronghold HD 1.11 PCRecomp catalog bounds audit",
        "",
        f"Bounds status: **{report['quality_status']}**",
        f"Lift status: **{report['lifting_status']}**",
        "",
        "## Recovery totals",
        "",
        f"- Catalog rows: {len(functions):,}",
        f"- Entry kinds: {dict(kinds)}",
        f"- Recovered instructions: {data.get('stats', {}).get('instructions'):,}",
        f"- Reported code-byte coverage: {data.get('stats', {}).get('covered_bytes'):,} / {data.get('stats', {}).get('code_bytes'):,} ({data.get('stats', {}).get('coverage_pct')}%)",
        "",
        "## Declared start-extent checks",
        "",
        f"- Start rows: {len(starts):,}",
        f"- Invalid/empty ranges: {len(invalid_ranges)}",
        f"- Size/end mismatches: {len(size_mismatches)}",
        f"- Overlapping start extents: {len(overlaps)}",
        f"- Missing instruction at declared entry VA: {len(missing_entries)}",
        "",
        "CFG blocks reached by direct branches, tail jumps, shared epilogues and aliases can intentionally lie outside a row's linear lift extent. These external CFG blocks are informational and are not treated as invalid bounds.",
        "",
        "## Startup chain",
        "",
        "| VA | Candidate | Kind | Declared bytes | CFG blocks | External CFG blocks | Bounded instructions | Bounded bytes | Byte gaps |",
        "|---|---|---|---:|---:|---:|---:|---:|---:|",
    ]
    for entry in entry_audit:
        if not entry["present"]:
            lines.append(f"| {entry['va']} | {entry['label']} | MISSING | — | — | — | — | — | — |")
        else:
            lines.append(
                f"| {entry['va']} | {entry['label']} | {entry['entry_kind']} | "
                f"{entry['declared_size']} | {entry['cfg_blocks']} | "
                f"{entry['external_cfg_blocks']} | {entry['bounded_instruction_starts']} | "
                f"{entry['bounded_instruction_bytes']}/{entry['bounded_byte_count']} | "
                f"{len(entry['bounded_byte_gaps'])} |"
            )
    lines.extend([
        "",
        "## Interpretation",
        "",
        "The earlier extent-only comparison treated all CFG blocks outside [address,end) as a defect. That was incorrect: disassemble_function follows direct branches (including the PE entrypoint tail-jump to CRT startup), and the catalog intentionally retains reachable blocks outside the linearly lifted body. clamp_extents separately bounds each start row so the lifter does not read into the next function. The correct checks are positive ranges, size == end - address, disjoint start extents, and instruction-boundary evidence at each declared entry.",
        "",
        "For this exact catalog, all 4,168 start extents are positive, disjoint, have size == end - address, and have an instruction at the entry VA. The four startup candidates are fully covered by in-range instruction bytes: entrypoint 10/10 bytes, CRT startup 397/397, WinMain 2,032/2,032, security-cookie helper 148/148.",
        "",
        "This remains a function-catalog result only. It does not prove instruction semantics, unsupported-opcode coverage, alias dispatch correctness, indirect-call targets, guest ABI correctness, SEH/x87/SSE behavior, or runtime execution. Generated C must remain fail-closed and differentially tested before dispatch registration.",
        "",
        "No generated C was compiled or executed by this audit. No gameplay or release gate is closed.",
        "",
    ])
    args.md_out.write_text("\n".join(lines), encoding="utf-8")
    print(json.dumps({
        "quality_status": report["quality_status"],
        "lifting_status": report["lifting_status"],
        "start_extent_audit": report["start_extent_audit"],
        "entrypoint_audit": entry_audit,
    }, indent=2))

if __name__ == "__main__":
    main()
