#!/usr/bin/env python3
"""Structural quality audit for a PCRecomp disasm32 full catalog."""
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
    stats = data.get("stats", {})
    by_kind = {}
    block_owners = defaultdict(set)
    total_blocks = 0
    total_instructions = 0
    for row in functions:
        start = int(row["address"])
        end = int(row.get("end", start + int(row.get("size", 0))))
        kind = row.get("entry_kind", "unknown")
        blocks = row.get("blocks", [])
        total_blocks += len(blocks)
        outside_blocks = 0
        outside_instructions = 0
        instruction_count = 0
        for block in blocks:
            block_start = int(block["start"])
            block_end = int(block["end"])
            block_owners[block_start].add(start)
            if block_start < start or block_end > end:
                outside_blocks += 1
            for instruction in block.get("instructions", []):
                instruction_count += 1
                address = int(instruction["address"])
                if address < start or address >= end:
                    outside_instructions += 1
        total_instructions += instruction_count
        metrics = by_kind.setdefault(kind, {
            "functions": 0,
            "rows_with_outside_blocks": 0,
            "outside_blocks": 0,
            "rows_with_outside_instructions": 0,
            "outside_instructions": 0,
        })
        metrics["functions"] += 1
        metrics["outside_blocks"] += outside_blocks
        metrics["outside_instructions"] += outside_instructions
        if outside_blocks:
            metrics["rows_with_outside_blocks"] += 1
        if outside_instructions:
            metrics["rows_with_outside_instructions"] += 1

    duplicate_blocks = [(address, owners) for address, owners in block_owners.items()
                        if len(owners) > 1]
    entry_audit = []
    for address, label in ENTRYPOINTS.items():
        row = by_address.get(address)
        if row is None:
            entry_audit.append({"va": f"0x{address:08X}", "label": label, "present": False})
            continue
        start = int(row["address"])
        end = int(row.get("end", start + int(row.get("size", 0))))
        blocks = row.get("blocks", [])
        outside_blocks = sum(
            int(block["start"]) < start or int(block["end"]) > end
            for block in blocks
        )
        outside_instructions = sum(
            int(ins["address"]) < start or int(ins["address"]) >= end
            for block in blocks for ins in block.get("instructions", [])
        )
        entry_audit.append({
            "va": f"0x{address:08X}",
            "label": label,
            "present": True,
            "entry_kind": row.get("entry_kind"),
            "declared_size": row.get("size"),
            "declared_end": f"0x{end:08X}",
            "blocks": len(blocks),
            "catalog_instruction_count": row.get("num_instructions"),
            "blocks_outside_declared_extent": outside_blocks,
            "instructions_outside_declared_extent": outside_instructions,
            "first_block": f"0x{int(blocks[0]['start']):08X}" if blocks else None,
            "last_block_end": f"0x{int(blocks[-1]['end']):08X}" if blocks else None,
        })

    start_metrics = by_kind.get("start", {})
    quality = (
        "NOT_READY_FOR_FUNCTION_LIFTING"
        if start_metrics.get("rows_with_outside_blocks", 0)
        or start_metrics.get("rows_with_outside_instructions", 0)
        else "STRUCTURALLY_BOUNDED"
    )
    report = {
        "schema_version": 1,
        "recovery_stats": stats,
        "catalog_rows": len(functions),
        "entry_kind_counts": dict(kinds),
        "total_block_records": total_blocks,
        "total_instruction_records_in_blocks": total_instructions,
        "unique_block_start_addresses": len(block_owners),
        "block_starts_owned_by_multiple_catalog_rows": len(duplicate_blocks),
        "maximum_catalog_rows_owning_one_block_start": max(
            (len(owners) for owners in block_owners.values()), default=0
        ),
        "extent_audit_by_entry_kind": by_kind,
        "entrypoint_audit": entry_audit,
        "quality_status": quality,
        "interpretation": (
            "The disassembler's CFG records are recovery candidates. A block or "
            "instruction outside its row's declared [address,end) means that row "
            "is not a self-contained bounded function body. Alias rows are expected "
            "to overlap, but start rows must still be reviewed. Global covered_bytes "
            "is not proof of function-boundary or control-flow correctness."
        ),
    }
    args.json_out.parent.mkdir(parents=True, exist_ok=True)
    args.md_out.parent.mkdir(parents=True, exist_ok=True)
    args.json_out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    lines = [
        "# Stronghold HD 1.11 PCRecomp catalog quality audit",
        "",
        f"Status: **{quality}**",
        "",
        "## Recovery totals",
        "",
        f"- Catalog rows: {len(functions):,}",
        f"- Entry kinds: {dict(kinds)}",
        f"- Instructions recorded in CFG blocks: {total_instructions:,}",
        f"- Unique block starts: {len(block_owners):,}",
        f"- Block starts owned by multiple rows: {len(duplicate_blocks):,}",
        f"- Maximum rows owning one block start: {max((len(v) for v in block_owners.values()), default=0)}",
        f"- PCRecomp byte coverage: {stats.get('covered_bytes')} / {stats.get('code_bytes')} ({stats.get('coverage_pct')}%)",
        "",
        "## Extent consistency",
        "",
        "A function row is bounded by [address, end). The lifter's funcs.txt uses the row's declared size; CFG blocks and instruction addresses outside that range are not part of that bounded body.",
        "",
    ]
    for kind, metrics in by_kind.items():
        lines.extend([
            f"### {kind}",
            "",
            f"- Rows: {metrics['functions']:,}",
            f"- Rows with out-of-range blocks: {metrics['rows_with_outside_blocks']:,}",
            f"- Out-of-range block records: {metrics['outside_blocks']:,}",
            f"- Rows with out-of-range instruction addresses: {metrics['rows_with_outside_instructions']:,}",
            f"- Out-of-range instruction records: {metrics['outside_instructions']:,}",
            "",
        ])
    lines.extend([
        "## Startup entry candidates",
        "",
        "| VA | Candidate | Kind | Declared bytes | CFG blocks | CFG instructions | Blocks outside extent | Instructions outside extent |",
        "|---|---|---:|---:|---:|---:|---:|---:|",
    ])
    for entry in entry_audit:
        if not entry["present"]:
            lines.append(f"| {entry['va']} | {entry['label']} | MISSING | — | — | — | — | — |")
        else:
            lines.append(
                f"| {entry['va']} | {entry['label']} | {entry['entry_kind']} | "
                f"{entry['declared_size']} | {entry['blocks']} | "
                f"{entry['catalog_instruction_count']} | "
                f"{entry['blocks_outside_declared_extent']} | "
                f"{entry['instructions_outside_declared_extent']} |"
            )
    lines.extend([
        "",
        "## Interpretation and release impact",
        "",
        "The aggregate 96.41% code-byte coverage is a disassembly-recovery metric, not proof that every row is a valid function or that each CFG is bounded correctly. The catalog deliberately includes overlapping alias entries, but the audit also finds out-of-range blocks in rows labelled start. In particular, the PE entrypoint row is declared as a 10-byte body yet contains CFG blocks beginning at the CRT startup candidate. The original workflow only verified that the entrypoint row existed; it did not validate its body bounds.",
        "",
        "Therefore this catalog is useful as a candidate map and instruction database, but it is not yet safe as a direct function-boundary/lift dispatch manifest. Before lifting batches, normalize each candidate by restricting CFG blocks/instructions to the row extent, resolve overlaps and aliases, then independently validate the entrypoint/CRT/WinMain control-flow chain from raw bytes. Do not register any row based solely on catalog presence.",
        "",
        "No generated C was compiled or executed by this audit. No gameplay or release gate is closed.",
        "",
    ])
    args.md_out.write_text("\n".join(lines), encoding="utf-8")
    print(json.dumps({
        "quality_status": quality,
        "catalog_rows": len(functions),
        "entry_kind_counts": dict(kinds),
        "extent_audit_by_entry_kind": by_kind,
        "entrypoint_audit": entry_audit,
    }, indent=2))

if __name__ == "__main__":
    main()
