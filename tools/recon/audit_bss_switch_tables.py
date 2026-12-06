#!/usr/bin/env python3
"""Audit the four runtime-initialized Stronghold HD BSS jump tables."""
from __future__ import annotations
import argparse, hashlib, json, re, subprocess
from pathlib import Path

EXPECTED_SIZE = 2787616
EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
TEXT_START, TEXT_END = 0x00401000, 0x005517B6
ALLOCATOR_CALLS = {0x00440001:0x0071CC80,0x00440017:0x007EC140,0x0044002D:0x0071CC00,0x00440043:0x00641F80}
TABLE_RUNS = [
 {"base":0x0071CC80,"start":0x00440E99,"end":0x00440F9B,"dispatch":0x004402D4,"mask":0x00440261},
 {"base":0x007EC140,"start":0x00440F9B,"end":0x0044109D,"dispatch":0x004402DB,"mask":0x00440261},
 {"base":0x0071CC00,"start":0x0044472D,"end":0x0044482F,"dispatch":0x00442B28,"mask":0x00442ADF},
 {"base":0x00641F80,"start":0x0044482F,"end":0x00444931,"dispatch":0x00442B39,"mask":0x00442ADF},
]
INSN_RE = re.compile(r"^\s*([0-9a-fA-F]+):\s+((?:[0-9a-fA-F]{2}\s+)+)([A-Za-z][A-Za-z0-9.]*)\s*(.*?)\s*$")

def fail(message):
    raise SystemExit("BSS_SWITCH_AUDIT_FAIL: " + message)

def disassemble(exe):
    raw = subprocess.check_output(["objdump","-d","-Mintel","--section=.text",str(exe)],text=True)
    ins = {}
    for line in raw.splitlines():
        m = INSN_RE.match(line)
        if m:
            ins[int(m.group(1),16)] = {"mnemonic":m.group(3).lower(),"operands":m.group(4).strip()}
    return ins

def extract_table(ins, run):
    eax, slots = None, {}
    for va in sorted(x for x in ins if run["start"] <= x < run["end"]):
        row = ins[va]
        mn, op = row["mnemonic"], row["operands"].replace(" ","")
        m = re.fullmatch(r"eax,0x([0-9a-f]+)",op) if mn == "mov" else None
        if m:
            eax = int(m.group(1),16)
            continue
        m = re.fullmatch(r"DWORDPTR\[edi(?:\+0x([0-9a-f]+))?\],eax",op) if mn == "mov" else None
        if m and eax is not None:
            off = int(m.group(1),16) if m.group(1) else 0
            if off % 4: fail("unaligned store at 0x%08X" % va)
            idx = off // 4
            if idx in slots: fail("duplicate slot %d at table 0x%08X" % (idx,run["base"]))
            slots[idx] = {"target":eax,"store_va":va}
            eax = None
        elif mn != "mov":
            eax = None
    if sorted(slots) != list(range(32)):
        fail("table 0x%08X expected 32 contiguous stores, got %s" % (run["base"],sorted(slots)))
    return slots

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe",type=Path,required=True)
    ap.add_argument("--json-out",type=Path,required=True)
    ap.add_argument("--md-out",type=Path,required=True)
    ap.add_argument("--seed-json-out",type=Path,required=True)
    ap.add_argument("--catalog",type=Path)
    args = ap.parse_args()
    data = args.exe.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if len(data) != EXPECTED_SIZE or digest != EXPECTED_SHA256:
        fail("unpinned source: %d bytes SHA-256 %s" % (len(data),digest))
    ins = disassemble(args.exe)
    for call_va, base in ALLOCATOR_CALLS.items():
        call = ins.get(call_va)
        if not call or call["mnemonic"] != "call" or "0x45f270" not in call["operands"].lower():
            fail("allocator call mismatch at 0x%08X" % call_va)
        expected = [(call_va-17,"push","0x%x" % base),(call_va-12,"push","0x0"),(call_va-10,"push","0x80")]
        for va,mn,operand in expected:
            row = ins.get(va)
            if not row or row["mnemonic"] != mn or operand not in row["operands"].lower().replace(" ",""):
                fail("allocator extent mismatch at 0x%08X" % va)
    for va in (0x00440261,0x00442ADF):
        row = ins.get(va)
        if not row or row["mnemonic"] != "and" or row["operands"].replace(" ","").lower() != "cl,0x1f":
            fail("dispatch index mask mismatch at 0x%08X" % va)
    tables, targets = [], []
    for run in TABLE_RUNS:
        row = ins.get(run["dispatch"])
        jmp = "[ecx*4+0x%x]" % run["base"]
        if not row or row["mnemonic"] != "jmp" or jmp not in row["operands"].replace(" ","").lower():
            fail("dispatch base mismatch at 0x%08X" % run["dispatch"])
        slots = extract_table(ins,run)
        entries = []
        for idx in range(32):
            target = slots[idx]["target"]
            if not TEXT_START <= target < TEXT_END or target not in ins:
                fail("target 0x%08X is not a decoded .text instruction boundary" % target)
            entries.append({"index":idx,"slot_va":"0x%08X" % (run["base"]+4*idx),
                            "target_va":"0x%08X" % target,"initializer_store_va":"0x%08X" % slots[idx]["store_va"]})
            targets.append(target)
        tables.append({"base_va":"0x%08X" % run["base"],"allocation_bytes":128,"allocation_entries":32,
                       "initializer_range":["0x%08X" % run["start"],"0x%08X" % run["end"]],
                       "dispatch_va":"0x%08X" % run["dispatch"],"index_mask_va":"0x%08X" % run["mask"],
                       "index_domain":[0,31],"entry_count":32,"unique_targets":len({e["target_va"] for e in entries}),
                       "entries":entries})
    if len(targets) != 128 or len(set(targets)) != 128:
        fail("expected 128 unique targets, got %d / %d" % (len(targets),len(set(targets))))
    cfg = None
    if args.catalog:
        cat = json.loads(args.catalog.read_text(encoding="utf-8"))
        by_addr = {int(r["address"]):r for r in cat.get("functions",[])}
        missing,wrong,blocks = [],[],[]
        for target in targets:
            row = by_addr.get(target)
            if row is None:
                missing.append("0x%08X" % target); continue
            if row.get("entry_kind") != "alias": wrong.append({"va":"0x%08X" % target,"kind":row.get("entry_kind")})
            if not any(int(b["start"]) == target and any(int(i["address"]) == target for i in b.get("instructions",[])) for b in row.get("blocks",[])):
                blocks.append("0x%08X" % target)
        cfg = {"targets":len(targets),"missing_rows":missing,"wrong_entry_kind":wrong,"missing_entry_blocks":blocks,
               "pass":not (missing or wrong or blocks)}
        if not cfg["pass"]: fail("CFG alias validation failed: "+json.dumps(cfg))
    report = {"schema_version":1,"source":{"filename":args.exe.name,"bytes":len(data),"sha256":digest},
              "allocator":{"function_va":"0x0043FFF0","callee_va":"0x0045F270","table_count":4,"bytes_per_table":128,"zero_fill":True},
              "dispatch_index_proof":{"mask_instruction_vas":["0x00440261","0x00442ADF"],
                "operation":"AND CL, 0x1F after zero-extension/load; index is 0..31",
                "dispatch_vas":["0x%08X" % x["dispatch"] for x in TABLE_RUNS]},
              "tables":tables,"total_entries":len(targets),"unique_targets":len(set(targets)),
              "all_targets_decode_as_text_instruction_boundaries":True,"cfg_alias_root_check":cfg}
    args.json_out.parent.mkdir(parents=True,exist_ok=True); args.md_out.parent.mkdir(parents=True,exist_ok=True); args.seed_json_out.parent.mkdir(parents=True,exist_ok=True)
    args.json_out.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    args.seed_json_out.write_text(json.dumps(["0x%08X" % x for x in sorted(set(targets))],indent=2)+"\n",encoding="utf-8")
    lines = ["# Stronghold HD 1.11 - BSS switch-table audit","",
      "Source SHA-256: %s" % digest,"",
      "Four zero-filled BSS arrays each allocate 0x80 bytes and receive exactly 32 DWORD handler pointers.",
      "Both dispatch families mask CL with 0x1F before indexing, so every reachable index is 0..31.",
      "The former index-64 discrepancy was a register-tracking error: the high-bit branch tests BL, while the index is separately masked CL.","",
      "| Table base | Dispatch | Index domain | Entries | Unique targets |","|---|---|---:|---:|---:|"]
    for t in tables: lines.append("| %s | %s | 0..31 | 32 | %d |" % (t["base_va"],t["dispatch_va"],t["unique_targets"]))
    lines += ["","Total: %d initialized entries; %d unique .text targets." % (len(targets),len(set(targets))),
      "All targets decode at exact instruction boundaries in the pinned PE32. The seed file records them as CFG aliases, not new top-level function starts.",""]
    if cfg: lines += ["CFG alias-root check: %s." % ("PASS" if cfg["pass"] else "FAIL"),""]
    args.md_out.write_text("\n".join(lines),encoding="utf-8")
    print(json.dumps({"status":"PASS","source_sha256":digest,"tables":[{"base":t["base_va"],"dispatch":t["dispatch_va"],"entries":t["entry_count"],"unique_targets":t["unique_targets"]} for t in tables],
      "total_entries":len(targets),"unique_targets":len(set(targets)),"cfg_alias_root_check":cfg},indent=2))

if __name__ == "__main__":
    main()
