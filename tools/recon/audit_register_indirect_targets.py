#!/usr/bin/env python3
"""Resolve register-indirect CALLs with exact same-basic-block producers.

Only a write earlier in the same extent-bounded basic block is accepted. Exact
absolute IAT loads are mapped to the pinned PE import-coverage registry. Other
object/vtable/table/global producers remain candidates, never guessed targets.
"""
from __future__ import annotations
import argparse, collections, hashlib, json, re
from pathlib import Path
from typing import Any

EXPECTED_PE_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
GPR = {"eax":"eax","ax":"eax","al":"eax","ah":"eax","ebx":"ebx","bx":"ebx","bl":"ebx","bh":"ebx","ecx":"ecx","cx":"ecx","cl":"ecx","ch":"ecx","edx":"edx","dx":"edx","dl":"edx","dh":"edx","esi":"esi","si":"esi","edi":"edi","di":"edi","ebp":"ebp","bp":"ebp","esp":"esp","sp":"esp"}
WRITES = {"mov","movzx","movsx","lea","xor","and","or","add","sub","imul","shl","shr","sar","sal","neg","not","inc","dec","pop","bswap","rol","ror","rcl","rcr","adc","sbb","cmpxchg","cmpxchg8b","xadd","shld","shrd","bts","btr","btc","bsf","bsr","movd","movq","les","lds","lss","lfs","lgs"}
ABSOLUTE_DWORD = re.compile(r"^dword ptr \[\s*(0x[0-9a-f]+)\s*\]$")
INDEXED_DWORD = re.compile(r"^dword ptr \[\s*[a-z][a-z0-9]*\s*\*\s*4\s*\+\s*(0x[0-9a-f]+)\s*\]$")

def addr(value: Any) -> int:
    return int(value, 0) if isinstance(value, str) else int(value)

def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()

def written_registers(ins: dict[str, Any]) -> set[str]:
    mnemonic = str(ins.get("mnemonic", "")).lower()
    op = str(ins.get("op_str", "")).strip().lower()
    operands = [part.strip() for part in op.split(",")] if op else []
    written: set[str] = set()
    if mnemonic == "call":
        # The callee may clobber all Win32 x86 caller-saved GPRs. The CALL
        # site itself is resolved before this kill; later blocks must not
        # inherit stale EAX/ECX/EDX pointer values across an opaque callee.
        written.update({"eax", "ecx", "edx", "esp"})
    elif mnemonic in {"push", "pushf", "pushfd", "pushad", "pushaw"}:
        written.add("esp")
        if mnemonic in {"pushad", "pushaw"}:
            written.update({"eax","ebx","ecx","edx","esi","edi","ebp","esp"})
    elif mnemonic in {"pop", "popf", "popfd", "popad", "popaw"}:
        written.add("esp")
        if mnemonic in {"popad", "popaw"}:
            written.update({"eax","ebx","ecx","edx","esi","edi","ebp","esp"})
        elif operands:
            reg = GPR.get(operands[0])
            if reg: written.add(reg)
    elif mnemonic == "xchg":
        written.update(GPR[x] for x in operands if x in GPR)
    elif mnemonic in {"mul", "div", "idiv"} or (mnemonic == "imul" and len(operands) == 1):
        written.update({"eax", "edx"})
    elif mnemonic in {"cdq", "cwd"}:
        written.add("edx")
    elif mnemonic == "cbw":
        written.add("eax")
    elif mnemonic in {"cwde", "lodsb", "lodsw", "lodsd", "xlat"}:
        written.add("eax")
    elif mnemonic in {"lahf", "in", "aam", "aad", "daa", "das", "aaa", "aas"}:
        written.add("eax")
    elif mnemonic in {"movsb", "movsw", "movsd", "cmpsb", "cmpsw", "cmpsd"}:
        written.update({"esi", "edi"})
    elif mnemonic in {"stosb", "stosw", "stosd", "scasb", "scasw", "scasd", "insb", "insw", "insd"}:
        written.add("edi")
    elif mnemonic in {"outsb", "outsw", "outsd"}:
        written.add("esi")
    elif mnemonic in {"loop", "loope", "loopne", "jecxz"}:
        if mnemonic != "jecxz": written.add("ecx")
    elif mnemonic in WRITES or mnemonic.startswith("cmov") or mnemonic.startswith("set"):
        if operands:
            reg = GPR.get(operands[0])
            if reg: written.add(reg)
        if mnemonic in {"cmpxchg", "cmpxchg8b"}:
            written.add("eax")
            if mnemonic == "cmpxchg8b": written.add("edx")
        if mnemonic == "xadd" and len(operands) > 1:
            reg = GPR.get(operands[1])
            if reg: written.add(reg)
    elif mnemonic in {"enter", "leave"}:
        written.update({"esp", "ebp"})
    return written

def dest_reg(ins: dict[str, Any]) -> str | None:
    """Return the first explicit GPR destination, retained as a test helper."""
    mnemonic = str(ins.get("mnemonic", "")).lower()
    if mnemonic == "call": return "eax"
    op = str(ins.get("op_str", "")).strip().lower()
    if mnemonic in WRITES or mnemonic.startswith("cmov") or mnemonic.startswith("set"):
        return GPR.get(op.split(",", 1)[0].strip()) if op else None
    return None

def find_same_block_definition(block: dict[str, Any], call_index: int, register: str) -> dict[str, Any] | None:
    for index in range(call_index - 1, -1, -1):
        ins = block["instructions"][index]
        if register in written_registers(ins):
            return {"definition_va": addr(ins["address"]), "mnemonic": str(ins.get("mnemonic", "")).lower(), "op_str": str(ins.get("op_str", ""))}
    return None

def bounded_blocks(row: dict[str, Any]) -> list[dict[str, Any]]:
    lo, hi = addr(row["address"]), addr(row["end"])
    result = []
    for block in row.get("blocks", []):
        ins = sorted((i for i in block.get("instructions", []) if lo <= addr(i["address"]) < hi), key=lambda i: addr(i["address"]))
        if ins:
            result.append({"start": addr(block.get("start", ins[0]["address"])), "instructions": ins})
    return result

def import_map(path: Path) -> tuple[dict[int, dict[str, Any]], dict[str, Any]]:
    data = json.loads(path.read_text(encoding="utf-8"))
    source = data.get("source", {})
    if source.get("sha256") != EXPECTED_PE_SHA256 or source.get("bytes") != 2_787_616:
        raise ValueError("import-coverage source identity mismatch")
    imports = {int(item["iat_va"], 16): item for item in data.get("audit", {}).get("imports", [])}
    return imports, data

def classify_definition(definition: dict[str, Any], imports: dict[int, dict[str, Any]]) -> dict[str, Any]:
    op = definition["op_str"].strip().lower()
    mnemonic = definition["mnemonic"].strip().lower()
    pieces = op.split(",", 1)
    source = pieces[1].strip() if len(pieces) == 2 else ""
    match = ABSOLUTE_DWORD.fullmatch(source)
    if match and mnemonic != "mov":
        return {"kind":"MEMORY_BASED_COMPUTATION_CANDIDATE","mnemonic":mnemonic,"source_operand":source,"note":"Only an unconditional MOV is accepted as an exact IAT pointer load."}
    if match:
        slot = int(match.group(1), 16)
        imported = imports.get(slot)
        if imported:
            return {"kind":"IAT_IMPORT","iat_va":f"0x{slot:08X}","module":imported["module"],"symbol":imported["symbol"],"binding_status":imported["status"],"handler":imported.get("handler"),"binding_source":imported.get("binding_source")}
        return {"kind":"ABSOLUTE_NON_IAT_LOAD_CANDIDATE","source_va":f"0x{slot:08X}","note":"The runtime value and mutation history are not proven by this pass."}
    match = INDEXED_DWORD.fullmatch(source)
    if match:
        return {"kind":"INDEXED_TABLE_LOAD_CANDIDATE","table_base_va":f"0x{int(match.group(1),16):08X}"}
    if source.startswith("dword ptr ["):
        return {"kind":"OBJECT_OR_VTABLE_LOAD_CANDIDATE","operand":source}
    if source in GPR:
        return {"kind":"REGISTER_COPY_CANDIDATE","source_register":GPR[source]}
    if definition["mnemonic"] == "call":
        return {"kind":"CALL_RETURN_VALUE_CANDIDATE"}
    if source.startswith("0x"):
        return {"kind":"IMMEDIATE_VALUE_CANDIDATE","value":source}
    return {"kind":"OTHER_DEFINITION_CANDIDATE","operand":source}

def run_audit(catalog_path: Path, manifest_path: Path, import_path: Path) -> dict[str, Any]:
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    input_info = manifest.get("input", {})
    if input_info.get("sha256") != EXPECTED_PE_SHA256 or input_info.get("size_bytes") != 2_787_616:
        raise ValueError("PCRecomp manifest is not bound to the expected Stronghold.exe")
    imports, _ = import_map(import_path)
    catalog = json.loads(catalog_path.read_text(encoding="utf-8"))
    functions = catalog.get("functions")
    if not isinstance(functions, list) or not functions:
        raise ValueError("empty or malformed function catalog")
    starts = [(addr(row["address"]), addr(row["end"]), row) for row in functions if row.get("entry_kind") == "start"]
    raw_calls: dict[int, str] = {}
    for row in functions:
        if row.get("entry_kind") != "start": continue
        for block in row.get("blocks", []):
            for ins in block.get("instructions", []):
                if str(ins.get("mnemonic", "")).lower() == "call":
                    operand = str(ins.get("op_str", "")).strip().lower()
                    if operand in GPR: raw_calls.setdefault(addr(ins["address"]), GPR[operand])
    counters: collections.Counter[str] = collections.Counter()
    iat_calls: collections.Counter[str] = collections.Counter()
    iat_meta: dict[str, dict[str, Any]] = {}
    sites = []
    for call_va, register in sorted(raw_calls.items()):
        owners = [item for item in starts if item[0] <= call_va < item[1]]
        if len(owners) != 1:
            status = "NO_OWNER_FUNCTION" if not owners else "AMBIGUOUS_OWNER_FUNCTION"
            counters[status] += 1
            sites.append({"call_va":f"0x{call_va:08X}","register":register,"status":status})
            continue
        owner_va, _, owner = owners[0]
        found = None
        for block in bounded_blocks(owner):
            for index, ins in enumerate(block["instructions"]):
                if addr(ins["address"]) == call_va:
                    found = (block, index, ins)
                    break
            if found: break
        if not found:
            counters["CALL_ABSENT_FROM_OWNER_CFG"] += 1
            sites.append({"call_va":f"0x{call_va:08X}","owner_va":f"0x{owner_va:08X}","register":register,"status":"CALL_ABSENT_FROM_OWNER_CFG"})
            continue
        block, index, call_ins = found
        definition = find_same_block_definition(block, index, register)
        if definition is None:
            counters["NO_SAME_BLOCK_DEFINITION"] += 1
            sites.append({"call_va":f"0x{call_va:08X}","owner_va":f"0x{owner_va:08X}","register":register,"call_operand":call_ins.get("op_str"),"status":"NO_SAME_BLOCK_DEFINITION"})
            continue
        resolution = classify_definition(definition, imports)
        counters["SAME_BLOCK_DEFINITION"] += 1
        counters[resolution["kind"]] += 1
        if resolution["kind"] == "IAT_IMPORT":
            key = f"{resolution['module']}!{resolution['symbol']}"
            iat_calls[key] += 1
            iat_meta[key] = resolution
        sites.append({"call_va":f"0x{call_va:08X}","owner_va":f"0x{owner_va:08X}","register":register,"call_operand":call_ins.get("op_str"),"definition":definition,"resolution":resolution})
    return {
        "schema":"stronghold-hd-register-indirect-call-same-block-audit-v1",
        "source":{"pe32_sha256":EXPECTED_PE_SHA256,"pe32_bytes":2_787_616,"catalog":catalog_path.name,"catalog_sha256":sha256(catalog_path),"manifest":manifest_path.name,"import_coverage":import_path.name,"import_coverage_sha256":sha256(import_path)},
        "catalog":{"rows":len(functions),"start_rows":len(starts)},
        "counts":{"unique_register_indirect_call_sites":len(raw_calls),"same_block_definitions":counters["SAME_BLOCK_DEFINITION"],"no_same_block_definition":counters["NO_SAME_BLOCK_DEFINITION"],"no_owner_function":counters["NO_OWNER_FUNCTION"],"ambiguous_owner_function":counters["AMBIGUOUS_OWNER_FUNCTION"],"call_absent_from_owner_cfg":counters["CALL_ABSENT_FROM_OWNER_CFG"],"definition_sources":{k:v for k,v in counters.items() if k not in {"SAME_BLOCK_DEFINITION","NO_SAME_BLOCK_DEFINITION","NO_OWNER_FUNCTION","AMBIGUOUS_OWNER_FUNCTION","CALL_ABSENT_FROM_OWNER_CFG"}},"same_block_iat_calls":counters["IAT_IMPORT"],"unique_iat_imports_reached":len(iat_calls)},
        "iat_imports_reached":[{"import":key,**iat_meta[key],"same_block_call_count":iat_calls[key]} for key in sorted(iat_calls)],
        "sites":sites,
        "limitations":["Only a preceding definition within the same extent-bounded basic block is resolved.","No register value is propagated across basic-block edges in this pass.","An IAT symbol match proves imported identity, not ABI-equivalent side effects or runtime DLL loading.","Writable global pointer initial values are not promoted to resolved targets.","Object/vtable and indexed-table producers remain unresolved until their bounds and index domains are independently proven.","No call target is registered in the production guest dispatcher by this audit."]
    }


def bounded_cfg_blocks(row: dict[str, Any]) -> list[dict[str, Any]]:
    lo, hi = addr(row["address"]), addr(row["end"])
    out = []
    for block in row.get("blocks", []):
        ins = sorted((x for x in block.get("instructions", []) if lo <= addr(x["address"]) < hi), key=lambda x: addr(x["address"]))
        if ins:
            out.append({"start": addr(block.get("start", ins[0]["address"])), "successors": [addr(x) for x in block.get("successors", [])], "instructions": ins})
    return out

def full_width_copy(ins: dict[str, Any]) -> tuple[str, str] | None:
    if str(ins.get("mnemonic", "")).lower() != "mov":
        return None
    op = [x.strip().lower() for x in str(ins.get("op_str", "")).split(",")]
    regs = {"eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp"}
    return (op[0], op[1]) if len(op) == 2 and op[0] in regs and op[1] in regs else None

def resolve_cfg_calls(row: dict[str, Any], imports: dict[int, dict[str, Any]]) -> list[dict[str, Any]]:
    blocks = bounded_cfg_blocks(row)
    if not blocks:
        return []
    starts = {b["start"]: b for b in blocks}
    preds: dict[int, set[int]] = collections.defaultdict(set)
    for b in blocks:
        for succ in b["successors"]:
            if succ in starts:
                preds[succ].add(b["start"])
    indirect_jmp = any(str(i.get("mnemonic", "")).lower() == "jmp" and not re.fullmatch(r"0x[0-9a-f]+", str(i.get("op_str", "")).strip().lower()) for b in blocks for i in b["instructions"])
    if indirect_jmp:
        preds = collections.defaultdict(set)

    regs = {"eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp"}
    unknown = -1
    incoming = {b["start"]: {r: frozenset({unknown}) for r in regs} for b in blocks}
    outgoing = {k: dict(v) for k, v in incoming.items()}

    def run_block(block: dict[str, Any], state: dict[str, frozenset[int]]) -> dict[str, frozenset[int]]:
        cur = {r: set(v) for r, v in state.items()}
        for ins in block["instructions"]:
            mnemonic = str(ins.get("mnemonic", "")).lower()
            cp = full_width_copy(ins)
            killed = written_registers(ins)
            if cp:
                dst, src = cp
                cur[dst] = set(cur[src])
                killed.discard(dst)
            for reg in killed:
                if reg in cur:
                    # A CALL destroys the prior value of caller-saved registers.
                    # Its EAX result is also unknown (even when it happens to be
                    # a function pointer), so do not treat the call instruction
                    # as a concrete reaching definition for a later indirect CALL.
                    cur[reg] = {unknown} if mnemonic == "call" and reg in {"eax", "ecx", "edx"} else {addr(ins["address"])}
        return {r: frozenset(v) for r, v in cur.items()}

    changed, rounds = True, 0
    while changed and rounds < 256:
        changed, rounds = False, rounds + 1
        for b in sorted(blocks, key=lambda x: x["start"]):
            parents = preds[b["start"]]
            if parents:
                state = {r: frozenset().union(*(outgoing[p][r] for p in parents)) for r in regs}
            else:
                state = {r: frozenset({unknown}) for r in regs}
            out = run_block(b, state)
            if state != incoming[b["start"]] or out != outgoing[b["start"]]:
                incoming[b["start"]], outgoing[b["start"]] = state, out
                changed = True
    if changed:
        raise RuntimeError("CFG reaching definitions failed to converge")

    ins_by_va = {addr(i["address"]): i for b in blocks for i in b["instructions"]}
    results = []
    for b in blocks:
        for n, ins in enumerate(b["instructions"]):
            reg = GPR.get(str(ins.get("op_str", "")).strip().lower()) if str(ins.get("mnemonic", "")).lower() == "call" else None
            if not reg:
                continue
            state = {k: set(v) for k, v in incoming[b["start"]].items()}
            for prior in b["instructions"][:n]:
                cp = full_width_copy(prior)
                killed = written_registers(prior)
                if cp:
                    dst, src = cp
                    state[dst] = set(state[src])
                    killed.discard(dst)
                for k in killed:
                    if k in state:
                        # Keep the second, per-callsite replay identical to
                        # run_block() above.
                        state[k] = {unknown} if str(prior.get("mnemonic", "")).lower() == "call" and k in {"eax", "ecx", "edx"} else {addr(prior["address"])}
            defs = sorted(v for v in state[reg] if v != unknown)
            values = [classify_definition(ins_by_va[v], imports) for v in defs if v in ins_by_va]
            if unknown in state[reg] or not values:
                status, resolution = "UNKNOWN_OR_PARTIAL_PATH", {"kind": "UNRESOLVED"}
            else:
                signatures = {json.dumps(x, sort_keys=True) for x in values}
                exact_iat = [x for x in values if x.get("kind") == "IAT_IMPORT"]
                iat_ids = {(x.get("iat_va"), x.get("module"), x.get("symbol")) for x in exact_iat}
                if len(exact_iat) == len(values) and len(iat_ids) == 1:
                    status = "IAT_IMPORT_ALL_PATHS_SAME_TARGET" if len(defs) > 1 else "IAT_IMPORT_SINGLE_REACHING_DEF"
                    resolution = dict(exact_iat[0])
                    resolution["definitions"] = ["0x%08X" % x for x in defs]
                elif len(signatures) == 1:
                    status = "SINGLE_NON_IAT_CANDIDATE" if len(defs) == 1 else "MULTIPLE_PATHS_SAME_NON_IAT_CANDIDATE"
                    resolution = dict(values[0])
                else:
                    status, resolution = "MULTI_PATH_DIFFERENT_TARGETS", {"kind": "MULTIPLE_PATH_DEFINITIONS", "possible": values}
            results.append({"call_va": "0x%08X" % addr(ins["address"]), "owner_va": "0x%08X" % addr(row["address"]), "register": reg, "status": status, "has_indirect_jmp_in_owner": indirect_jmp, "resolution": resolution})
    return results

def run_audit_cfg(catalog_path: Path, manifest_path: Path, import_path: Path) -> dict[str, Any]:
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    source = manifest.get("input", {})
    if source.get("sha256") != EXPECTED_PE_SHA256 or source.get("size_bytes") != 2787616:
        raise ValueError("PCRecomp manifest PE identity mismatch")
    imports, _ = import_map(import_path)
    catalog = json.loads(catalog_path.read_text(encoding="utf-8"))
    functions = catalog.get("functions")
    if not isinstance(functions, list) or not functions:
        raise ValueError("empty CFG catalog")
    starts = [x for x in functions if x.get("entry_kind") == "start"]
    aliases = [x for x in functions if x.get("entry_kind") == "alias"]
    sites = set()
    for row in starts + aliases:
        for block in row.get("blocks", []):
            for ins in block.get("instructions", []):
                if str(ins.get("mnemonic", "")).lower() == "call" and GPR.get(str(ins.get("op_str", "")).strip().lower()):
                    sites.add(addr(ins["address"]))
    output, ownerless = [], []
    for va in sorted(sites):
        owners = []
        for row in starts + aliases:
            if addr(row["address"]) <= va < addr(row["end"]) and any(addr(i["address"]) == va for b in bounded_cfg_blocks(row) for i in b["instructions"]):
                owners.append(row)
        if not owners:
            ownerless.append("0x%08X" % va)
            continue
        owners.sort(key=lambda x: (addr(x["end"]) - addr(x["address"]), x.get("entry_kind") != "start"))
        row = owners[0]
        item = next((x for x in resolve_cfg_calls(row, imports) if x["call_va"] == "0x%08X" % va), None)
        if item is None:
            ownerless.append("0x%08X" % va)
        else:
            output.append(item)
    counts = collections.Counter(x["status"] for x in output)
    reached = collections.defaultdict(list)
    for x in output:
        v = x["resolution"]
        if v.get("kind") == "IAT_IMPORT":
            reached[v["module"] + "!" + v["symbol"]].append(x["call_va"])
    return {
        "schema": "stronghold-hd-register-indirect-call-cfg-reaching-definitions-v2",
        "source": {"pe32_sha256": EXPECTED_PE_SHA256, "catalog_sha256": sha256(catalog_path), "manifest": manifest_path.name, "import_coverage_sha256": sha256(import_path)},
        "catalog": {"rows": len(functions), "start_rows": len(starts), "alias_rows": len(aliases)},
        "counts": {"unique_register_indirect_call_sites": len(sites), "site_rows_with_owner": len(output), "no_owner": len(ownerless), "statuses": dict(counts), "exact_iat_import_sites": sum(len(v) for v in reached.values()), "unique_iat_import_symbols": len(reached), "unknown_or_partial": counts["UNKNOWN_OR_PARTIAL_PATH"], "multiple_path_conflicts": counts["MULTI_PATH_DIFFERENT_TARGETS"]},
        "iat_imports_reached": [{"import": k, "call_sites": v} for k, v in sorted(reached.items())],
        "no_owner_sites": ownerless,
        "sites": output,
        "limitations": ["CFG analysis does not prove runtime values for mutable globals/external state.", "An unresolved indirect JMP disables cross-block propagation in that function.", "Only full-width MOV register copies and exact unconditional MOV loads from IAT slots are treated as pointer provenance.", "Exact import identity is not ABI/runtime equivalence; DLL loading, forwarding and DllMain remain separate.", "Object/vtable/indexed-table candidates are not promoted to runtime targets.", "No target is registered in production dispatch by this audit."]
    }

def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--catalog", type=Path, required=True)
    ap.add_argument("--manifest", type=Path, required=True)
    ap.add_argument("--import-coverage", type=Path, required=True)
    ap.add_argument("--json-out", type=Path, required=True)
    ap.add_argument("--md-out", type=Path, required=True)
    args = ap.parse_args()
    report = run_audit_cfg(args.catalog, args.manifest, args.import_coverage)
    args.json_out.parent.mkdir(parents=True, exist_ok=True)
    args.md_out.parent.mkdir(parents=True, exist_ok=True)
    args.json_out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    c = report["counts"]
    lines = ["# Stronghold HD register-indirect CALL CFG audit", "", "Sites: %d" % c["unique_register_indirect_call_sites"], "Exact IAT sites: %d" % c["exact_iat_import_sites"], "IAT symbols: %d" % c["unique_iat_import_symbols"], "Unknown/partial: %d" % c["unknown_or_partial"], "Conflicts: %d" % c["multiple_path_conflicts"], "", "| Imported symbol | CALL sites |", "|---|---:|"]
    for item in report["iat_imports_reached"]:
        lines.append("| %s | %d |" % (item["import"], len(item["call_sites"])))
    lines.extend(["", "## Limitations", ""] + ["- " + x for x in report["limitations"]])
    args.md_out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("REGISTER_INDIRECT_CFG_REACHING_DEFS_PASS sites=%d iat=%d symbols=%d unknown=%d conflicts=%d" % (c["unique_register_indirect_call_sites"], c["exact_iat_import_sites"], c["unique_iat_import_symbols"], c["unknown_or_partial"], c["multiple_path_conflicts"]))

if __name__ == "__main__":
    main()
