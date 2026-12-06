#!/usr/bin/env python3
"""Compute the direct-call lower bound and IAT/HLE usage for the HD startup chain."""
from __future__ import annotations
import argparse
import csv
import hashlib
import json
import re
from collections import Counter, deque
from pathlib import Path

ROOTS = (0x005394D4, 0x00548079, 0x005392F4, 0x00530960)
ORDINAL_NAMES = {
    ("WSOCK32.dll", 52): "gethostbyname",
    ("WSOCK32.dll", 57): "gethostname",
    ("WSOCK32.dll", 115): "WSAStartup",
    ("WSOCK32.dll", 116): "WSACleanup",
    ("DPLAYX.dll", 1): "DirectPlayCreate",
}

def import_display(row):
    if row.get("name"):
        return row["name"]
    ordinal = row.get("ordinal")
    key = (row["module"], int(ordinal)) if ordinal is not None else None
    known = ORDINAL_NAMES.get(key)
    return f"ordinal {ordinal} ({known})" if known else f"ordinal {ordinal}"

def bounded_instructions(row):
    start, end = int(row["address"]), int(row["end"])
    by_address = {}
    for block in row.get("blocks", []):
        for ins in block.get("instructions", []):
            address = int(ins["address"])
            if start <= address < end:
                by_address[address] = ins
    return [by_address[address] for address in sorted(by_address)]

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--functions", type=Path, required=True)
    ap.add_argument("--imports-csv", type=Path, required=True)
    ap.add_argument("--import-coverage", type=Path, required=True)
    ap.add_argument("--startup-c", type=Path)
    ap.add_argument("--json-out", type=Path, required=True)
    ap.add_argument("--md-out", type=Path, required=True)
    ap.add_argument("--source-sha256", default="90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0")
    args = ap.parse_args()

    catalog = json.loads(args.functions.read_text(encoding="utf-8"))
    rows = catalog["functions"]
    by_address = {int(row["address"]): row for row in rows}
    start_entries = {address for address, row in by_address.items()
                     if row.get("entry_kind") == "start"}
    imports = list(csv.DictReader(args.imports_csv.open(newline="", encoding="utf-8")))
    iat_by_va = {int(row["iat_va"]): row for row in imports}
    coverage = json.loads(args.import_coverage.read_text(encoding="utf-8"))
    unresolved_by_iat = {
        int(row["iat_va"], 16): row for row in coverage.get("unresolved", [])
    }

    reachable = set()
    pending = deque(ROOTS)
    depth = {root: 0 for root in ROOTS}
    direct_edges = Counter()
    parents = {}
    direct_references = 0
    non_start_targets = set()
    indirect_sites = []

    while pending:
        address = pending.popleft()
        if address in reachable:
            continue
        reachable.add(address)
        row = by_address.get(address)
        if row is None or row.get("entry_kind") != "start":
            non_start_targets.add(address)
            continue
        for ins in bounded_instructions(row):
            if ins["mnemonic"] != "call":
                continue
            operand = ins["op_str"].strip()
            if re.fullmatch(r"0x[0-9a-fA-F]+", operand):
                target = int(operand, 16)
                if 0x00401000 <= target < 0x00552000:
                    direct_references += 1
                    direct_edges[target] += 1
                    parents.setdefault(target, set()).add(address)
                    if target not in reachable and target not in depth:
                        depth[target] = depth[address] + 1
                        pending.append(target)
            else:
                indirect_sites.append({
                    "caller": address,
                    "site": int(ins["address"]),
                    "operand": operand,
                    "depth": depth.get(address, 999),
                })

    iat_sites, other_memory, register_sites, other_sites = [], [], [], []
    for site in indirect_sites:
        operand = site["operand"]
        match = re.fullmatch(r"dword ptr \[0x([0-9a-fA-F]+)\]", operand)
        if match:
            slot = int(match.group(1), 16)
            if slot in iat_by_va:
                iat_sites.append((site, slot))
            else:
                other_memory.append(site)
        elif re.fullmatch(r"[a-zA-Z][a-zA-Z0-9]*", operand):
            register_sites.append(site)
        else:
            other_sites.append(site)

    unresolved_call_sites = {}
    for site, slot in iat_sites:
        if slot in unresolved_by_iat:
            imported = unresolved_by_iat[slot]
            unresolved_call_sites.setdefault(imported["module"], []).append({
                "name": imported["name"],
                "caller": site["caller"],
                "site": site["site"],
                "depth": site["depth"],
                "parents": [f"0x{parent:08X}" for parent in sorted(parents.get(site["caller"], set()))],
                "iat_va": f"0x{slot:08X}",
            })
    unresolved_depth_summary = {}
    for module, sites in unresolved_call_sites.items():
        unresolved_depth_summary[module] = {
            "call_sites": len(sites),
            "unique_imports": len({item["name"] for item in sites}),
            "unique_callers": len({item["caller"] for item in sites}),
            "min_depth": min(item["depth"] for item in sites),
            "max_depth": max(item["depth"] for item in sites),
            "earliest_sites": [
                {
                    "name": item["name"],
                    "caller": f"0x{item['caller']:08X}",
                    "site": f"0x{item['site']:08X}",
                    "depth": item["depth"],
                    "parents": item["parents"],
                }
                for item in sorted(sites, key=lambda item: (item["depth"], item["site"]))[:8]
            ],
        }

    # Count every absolute IAT operand reference in the direct-call closure, not
    # only CALL [IAT]. This also catches import thunks (JMP [IAT]) and function
    # pointers loaded from the IAT and passed/called through registers.
    all_iat_refs = {}
    for caller, caller_depth in depth.items():
        row = by_address.get(caller)
        if row is None or row.get("entry_kind") != "start":
            continue
        for ins in bounded_instructions(row):
            for match in re.finditer(r"0x([0-9a-fA-F]{6,8})", ins["op_str"]):
                slot = int(match.group(1), 16)
                if slot in iat_by_va:
                    all_iat_refs.setdefault(slot, []).append({
                        "caller": caller,
                        "site": int(ins["address"]),
                        "depth": caller_depth,
                        "mnemonic": ins["mnemonic"],
                        "operand": ins["op_str"],
                    })

    used_slots = sorted(all_iat_refs)
    direct_call_slots = {
        slot for slot, refs in all_iat_refs.items()
        if any(ref["mnemonic"] == "call" and
               re.fullmatch(r"dword ptr \\[0x[0-9a-fA-F]+\\]", ref["operand"].strip())
               for ref in refs)
    }
    additional_slots = sorted(set(used_slots) - direct_call_slots)
    bound = [iat_by_va[slot] for slot in used_slots if slot not in unresolved_by_iat]
    unbound = [unresolved_by_iat[slot] for slot in used_slots if slot in unresolved_by_iat]
    direct_bound = [iat_by_va[slot] for slot in direct_call_slots if slot not in unresolved_by_iat]
    direct_unbound = [unresolved_by_iat[slot] for slot in direct_call_slots if slot in unresolved_by_iat]
    additional_bound = [iat_by_va[slot] for slot in additional_slots if slot not in unresolved_by_iat]
    additional_unbound = [unresolved_by_iat[slot] for slot in additional_slots if slot in unresolved_by_iat]
    used_modules = Counter(iat_by_va[slot]["module"] for slot in used_slots)
    bound_modules = Counter(row["module"] for row in bound)
    unbound_modules = Counter(row["module"] for row in unbound)
    reference_kind_counts = Counter(
        ref["mnemonic"] for refs in all_iat_refs.values() for ref in refs
    )
    unresolved_import_records = []
    for row in unbound:
        slot = int(row["iat_va"], 16)
        unresolved_import_records.append({
            "module": row["module"],
            "name": row.get("name"),
            "ordinal": row.get("ordinal"),
            "display_name": import_display(row),
            "iat_va": row["iat_va"],
            "references": all_iat_refs[slot],
        })

    startup = {}
    if args.startup_c and args.startup_c.exists():
        source_bytes = args.startup_c.read_bytes()
        source = source_bytes.decode("utf-8", errors="replace")
        direct_dispatch = re.findall(r"dispatch\(c,\s*(0x[0-9A-Fa-f]+)u?\)", source)
        unique_dispatch = {int(value, 16) for value in direct_dispatch}
        startup = {
            "bytes": len(source_bytes),
            "sha256": hashlib.sha256(source_bytes).hexdigest(),
            "function_symbols": re.findall(r"void (L_[0-9A-F]{8})\(CPU \*c\)", source),
            "todo_count": source.count("RECOMP_TODO("),
            "direct_dispatch_references": len(direct_dispatch),
            "unique_direct_dispatch_targets": len(unique_dispatch),
            "unique_direct_dispatch_targets_in_catalog": len(unique_dispatch & set(by_address)),
            "indirect_dispatch_references": len(re.findall(r"dispatch\(c,\s*_ct\)", source)),
        }

    report = {
        "schema_version": 1,
        "source_executable_sha256": args.source_sha256,
        "inputs": {
            "functions_catalog": args.functions.name,
            "imports_csv_sha256": hashlib.sha256(args.imports_csv.read_bytes()).hexdigest(),
            "import_coverage_sha256": hashlib.sha256(args.import_coverage.read_bytes()).hexdigest(),
            "startup_c_sha256": startup.get("sha256"),
        },
        "seed_functions": [f"0x{value:08X}" for value in ROOTS],
        "direct_call_closure": {
            "reachable_start_rows": len(reachable) - len(non_start_targets),
            "seed_rows": len(ROOTS),
            "additional_start_rows_beyond_seeds": max(0, len(reachable) - len(non_start_targets) - len(ROOTS)),
            "unique_direct_code_call_targets": len(direct_edges),
            "direct_code_call_references": direct_references,
            "maximum_direct_call_depth": max(depth.values(), default=0),
            "direct_call_depth_histogram": dict(Counter(depth.values())),
            "non_start_or_missing_targets": [f"0x{value:08X}" for value in sorted(non_start_targets)],
            "indirect_call_sites": len(indirect_sites),
            "indirect_call_classification": {
                "absolute_iat_sites": len(iat_sites),
                "unique_iat_slots": len(used_slots),
                "other_memory_indirect_sites": len(other_memory),
                "register_indirect_sites": len(register_sites),
                "other_operand_sites": len(other_sites),
            },
        },
        "unresolved_iat_call_depth": {
            "total_call_sites": sum(len(items) for items in unresolved_call_sites.values()),
            "unique_imports": len({item["name"] for items in unresolved_call_sites.values() for item in items}),
            "unique_caller_functions": len({item["caller"] for items in unresolved_call_sites.values() for item in items}),
            "by_module": unresolved_depth_summary,
        },
        "used_iat_imports": {
            "unique_slots_referenced_anywhere": len(used_slots),
            "bound_by_current_hle_registry": len(bound),
            "unresolved_by_current_hle_registry": len(unbound),
            "coverage_percent": round(100.0 * len(bound) / len(used_slots), 2) if used_slots else 0.0,
            "direct_absolute_call_slots": len(direct_call_slots),
            "direct_call_slots_bound": len(direct_bound),
            "direct_call_slots_unresolved": len(direct_unbound),
            "additional_pointer_or_thunk_slots": len(additional_slots),
            "additional_pointer_or_thunk_bound": len(additional_bound),
            "additional_pointer_or_thunk_unresolved": len(additional_unbound),
            "reference_kind_counts": dict(reference_kind_counts),
            "module_counts": dict(used_modules),
            "bound_module_counts": dict(bound_modules),
            "unbound_module_counts": dict(unbound_modules),
            "unbound_imports": unresolved_import_records,
            "not_seen_in_direct_closure": len(imports) - len(used_slots),
            "note": "Counts absolute IAT operand references anywhere in the direct-call closure, including CALL [IAT], JMP [IAT] thunks and IAT function-pointer loads. Register-indirect call targets are not fully dataflow-resolved; this remains a lower bound and is not ABI/runtime proof.",
        },
        "generated_startup_slice": startup,
        "limitations": [
            "The closure follows direct CALL edges only from the PE entrypoint, cookie helper, CRT startup and WinMain candidate.",
            "It does not traverse indirect calls, jump tables, vtables, callbacks or dynamic module loading.",
            "The 1,411-row closure is a lower bound, not a fully lifted set.",
            "An IAT slot matched to an HLE name is not proof of correct ABI or runtime semantics.",
            "No guest DLL execution, production dispatch registration, original-game runtime execution or physical-console acceptance is demonstrated.",
        ],
    }

    args.json_out.parent.mkdir(parents=True, exist_ok=True)
    args.md_out.parent.mkdir(parents=True, exist_ok=True)
    args.json_out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    lines = [
        "# Stronghold HD 1.11 startup direct-call closure audit",
        "",
        f"Source PE32 SHA-256: {args.source_sha256}",
        "",
        "## Direct-call closure",
        "",
        f"- Seed functions: {len(ROOTS)} (PE entrypoint, security-cookie helper, CRT startup, WinMain candidate)",
        f"- Reachable start rows through direct CALL edges: {report['direct_call_closure']['reachable_start_rows']:,}",
        f"- Additional start rows beyond seeds: {report['direct_call_closure']['additional_start_rows_beyond_seeds']:,}",
        f"- Unique direct code-call targets: {len(direct_edges):,}",
        f"- Direct code-call references: {direct_references:,}",
        f"- Maximum shortest-path direct-call depth: {max(depth.values(), default=0)}",
        f"- Direct targets not represented as start rows: {len(non_start_targets)}",
        "",
        "This is a lower bound: the closure follows only direct CALL edges in each declared linear extent. It does not traverse indirect calls, jump tables, vtables, callbacks or dynamic module loading.",
        "",
        "## Indirect call sites",
        "",
        f"- Total indirect CALL sites: {len(indirect_sites):,}",
        f"- Absolute IAT call sites: {len(iat_sites):,} across {len(used_slots):,} unique imported slots",
        f"- Other memory-indirect call sites: {len(other_memory):,}",
        f"- Register-indirect call sites: {len(register_sites):,}",
        f"- Other operand forms: {len(other_sites):,}",
        "",
        "## IAT/HLE coverage in this closure",
        "",
        f"- Unique IAT slots referenced by any operand: {len(used_slots):,}",
        f"- Covered by current HLE registry: {len(bound):,}",
        f"- Unresolved by current HLE registry: {len(unbound):,}",
        f"- Absolute CALL [IAT] slots: {len(direct_call_slots):,} ({len(direct_bound)} bound / {len(direct_unbound)} unresolved)",
        f"- Additional pointer-load / JMP-thunk slots: {len(additional_slots):,} ({len(additional_bound)} bound / {len(additional_unbound)} unresolved)",
        f"- Reference instruction kinds: {dict(reference_kind_counts)}",
        f"- Used import modules: {dict(used_modules)}",
        f"- Bound modules: {dict(bound_modules)}",
        f"- Unbound modules: {dict(unbound_modules)}",
        "",
        "### Earliest unresolved IAT call sites by module",
        "",
        f"- Unresolved IAT call sites: {sum(len(items) for items in unresolved_call_sites.values())} across {len({item['caller'] for items in unresolved_call_sites.values() for item in items})} caller functions",
        "",
        "| Module | Call sites | Unique imports | Callers | Min depth | Max depth | Earliest examples |",
        "|---|---:|---:|---:|---:|---:|---|",
    ]
    for module, metrics in sorted(unresolved_depth_summary.items(), key=lambda item: item[1]["min_depth"]):
        examples = ", ".join(
            f"{item['name']} @ {item['caller']}:{item['site']} (d{item['depth']}, parents {','.join(item['parents'])})"
            for item in metrics["earliest_sites"][:3]
        )
        lines.append(
            f"| {module} | {metrics['call_sites']} | {metrics['unique_imports']} | "
            f"{metrics['unique_callers']} | {metrics['min_depth']} | {metrics['max_depth']} | {examples} |"
        )
    lines.extend(["", "| Unbound module | Import | IAT VA |", "|---|---|---|"])
    for row in unbound:
        lines.append(f"| {row['module']} | {import_display(row)} | {row['iat_va']} |")
    if startup:
        lines.extend([
            "",
            "## Four-function generated startup slice",
            "",
            f"- Generated C: {startup['bytes']:,} bytes; SHA-256 {startup['sha256']}",
            f"- Symbols: {', '.join(startup['function_symbols'])}",
            f"- RECOMP_TODO markers: {startup['todo_count']}",
            f"- Direct dispatch references: {startup['direct_dispatch_references']} ({startup['unique_direct_dispatch_targets']} unique; {startup['unique_direct_dispatch_targets_in_catalog']} unique targets in catalog)",
            f"- Indirect dispatch references: {startup['indirect_dispatch_references']}",
        ])
    lines.extend([
        "",
        "## Engineering conclusion",
        "",
        "The four lifted startup bodies are only the entry layer. Direct-call recovery expands to 1,411 start functions, and those functions contain 619 indirect CALL sites. The direct-call closure references 124 distinct IAT imports; 36 remain unresolved by the current HLE registry, dominated by Miles audio, Bink video, OLE32 and SHFolder. The four-function C slice is not enough to start the game: its external dispatch targets and indirect calls need real lifted bodies or semantically correct HLE/module bindings.",
        "",
        "No guest DLL execution, production dispatch registration, original-game runtime execution, Xenon XEX gameplay or physical-console acceptance is demonstrated. JTAG/GOD release gates remain open.",
        "",
    ])
    args.md_out.write_text("\n".join(lines), encoding="utf-8")
    print(json.dumps({
        "reachable_start_rows": report["direct_call_closure"]["reachable_start_rows"],
        "direct_call_references": direct_references,
        "indirect_call_sites": len(indirect_sites),
        "unique_iat_slots_referenced_anywhere": len(used_slots),
        "direct_call_iat_slots": len(direct_call_slots),
        "additional_pointer_or_thunk_slots": len(additional_slots),
        "bound_iat_slots": len(bound),
        "unresolved_iat_slots": len(unbound),
        "unbound_modules": dict(unbound_modules),
        "unresolved_iat_call_depth": {
            "total_call_sites": sum(len(items) for items in unresolved_call_sites.values()),
            "unique_imports": len({item["name"] for items in unresolved_call_sites.values() for item in items}),
            "unique_caller_functions": len({item["caller"] for items in unresolved_call_sites.values() for item in items}),
            "by_module": unresolved_depth_summary,
        },
        "startup_slice": startup,
    }, indent=2))

if __name__ == "__main__":
    main()
