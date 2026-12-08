#!/usr/bin/env python3
"""Prove the bounded Stronghold HD 1.11 initializer table and export PCRecomp roots."""
from __future__ import annotations
import argparse, hashlib, json, re, shutil, struct, subprocess
from pathlib import Path

SIZE = 2_787_616
SHA = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
BASE = 0x00400000
TEXT = (0x00401000, 0x001507B6, 0x1000, 0x151000)
RDATA = (0x00552000, 0x000134E0, 0x152000, 0x14000)
TABLE_START, TABLE_END = 0x0055231C, 0x00552728
LOOP_BYTES = {
    0x00538210: "be1c235500", 0x00538215: "8bc6",
    0x00538217: "bf28275500", 0x0053821c: "3bc7",
    0x00538221: "8b06", 0x00538223: "85c0",
    0x00538225: "7402", 0x00538227: "ffd0",
    0x00538229: "83c604", 0x0053822c: "3bf7",
    0x0053822e: "72f1",
}
INSN = re.compile(r"^\s*([0-9a-fA-F]+):\s+((?:[0-9a-fA-F]{2}\s+)+)([A-Za-z][A-Za-z0-9.]*)\s*(.*?)\s*$")

class AuditError(ValueError):
    pass

def fit(total, off, size):
    return off >= 0 and size >= 0 and off <= total and size <= total - off

class PE:
    def __init__(self, data):
        if len(data) != SIZE or hashlib.sha256(data).hexdigest() != SHA:
            raise AuditError("source PE size/SHA-256 mismatch")
        if data[:2] != b"MZ":
            raise AuditError("invalid DOS signature")
        nt = struct.unpack_from("<I", data, 0x3c)[0]
        if not fit(len(data), nt, 24) or data[nt:nt+4] != b"PE\0\0":
            raise AuditError("invalid PE signature")
        coff = nt + 4
        if struct.unpack_from("<H", data, coff)[0] != 0x14c:
            raise AuditError("source PE is not i386")
        nsec = struct.unpack_from("<H", data, coff+2)[0]
        osize = struct.unpack_from("<H", data, coff+16)[0]
        opt = coff + 20
        if osize < 96 or not fit(len(data), opt, osize) or struct.unpack_from("<H",data,opt)[0] != 0x10b:
            raise AuditError("invalid PE32 optional header")
        if struct.unpack_from("<I",data,opt+28)[0] != BASE:
            raise AuditError("unexpected PE image base")
        table = opt + osize
        if not fit(len(data),table,nsec*40):
            raise AuditError("truncated PE section table")
        self.data, self.sections = data, {}
        for n in range(nsec):
            o = table + n*40
            name = data[o:o+8].split(b"\0",1)[0].decode("ascii")
            vs, rva, rs, ro = struct.unpack_from("<IIII",data,o+8)
            self.sections[name] = (BASE+rva,vs,ro,rs)
        if self.sections.get(".text") != TEXT or self.sections.get(".rdata") != RDATA:
            raise AuditError("unexpected .text/.rdata layout")
    def read(self, va, size):
        for sva,vs,ro,rs in self.sections.values():
            delta = va-sva
            if 0 <= delta and delta+size <= rs:
                off = ro+delta
                if fit(len(self.data),off,size):
                    return self.data[off:off+size]
        raise AuditError("VA is not in raw-backed section: 0x%08X" % va)
    def u32(self, va):
        return struct.unpack("<I",self.read(va,4))[0]

def parse_targets(values, text_start, text_end):
    if not values or values[0] != 0:
        raise AuditError("expected first initializer entry to be NULL")
    if any(v == 0 for v in values[1:]):
        raise AuditError("unexpected NULL hole inside initializer table")
    targets = [v for v in values if v]
    if any(not text_start <= v < text_end for v in targets):
        raise AuditError("initializer pointer outside .text")
    if len(set(targets)) != len(targets):
        raise AuditError("duplicate initializer pointer")
    return sorted(targets)

def instruction_starts(disassembly):
    return {int(m.group(1),16) for line in disassembly.splitlines() if (m := INSN.match(line))}

def validate_catalog(path, targets):
    doc=json.loads(path.read_text(encoding="utf-8"))
    rows=doc.get("functions")
    if not isinstance(rows,list) or not rows:
        raise AuditError("empty PCRecomp catalog")
    by={}
    for row in rows:
        raw=row["address"]; va=int(raw,0) if isinstance(raw,str) else int(raw)
        by.setdefault(va,[]).append(row)
    missing=[]; wrong=[]; no_entry=[]
    for va in targets:
        candidates=by.get(va,[])
        starts=[r for r in candidates if r.get("entry_kind")=="start"]
        if not candidates: missing.append("0x%08X"%va); continue
        if not starts: wrong.append("0x%08X"%va); continue
        found=False
        for row in starts:
            for block in row.get("blocks",[]):
                for ins in block.get("instructions",[]):
                    raw=ins.get("address",-1); ins_va=int(raw,0) if isinstance(raw,str) else int(raw)
                    if ins_va==va: found=True; break
                if found: break
            if found: break
        if not found: no_entry.append("0x%08X"%va)
    result={"targets":len(targets),"missing_rows":missing,"wrong_entry_kind":wrong,"missing_entry_instructions":no_entry,
            "pass":not (missing or wrong or no_entry)}
    if not result["pass"]:
        raise AuditError("initializer roots absent from PCRecomp catalog: "+json.dumps(result))
    return result

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--exe",type=Path,required=True)
    ap.add_argument("--json-out",type=Path,required=True)
    ap.add_argument("--md-out",type=Path,required=True)
    ap.add_argument("--seed-json-out",type=Path,required=True)
    ap.add_argument("--catalog",type=Path)
    ap.add_argument("--objdump",default="objdump")
    a=ap.parse_args()
    data=a.exe.read_bytes(); pe=PE(data)
    for va,hexbytes in LOOP_BYTES.items():
        expected=bytes.fromhex(hexbytes); actual=pe.read(va,len(expected))
        if actual != expected:
            raise AuditError("initializer loop bytes mismatch at 0x%08X: %s != %s"%(va,actual.hex(),hexbytes))
    span=TABLE_END-TABLE_START
    if span<=0 or span%4:
        raise AuditError("invalid table bounds")
    count=span//4
    values=[pe.u32(TABLE_START+i*4) for i in range(count)]
    targets=parse_targets(values,TEXT[0],TEXT[0]+TEXT[1])
    if count!=259 or len(targets)!=258:
        raise AuditError("table cardinality mismatch: slots=%d roots=%d"%(count,len(targets)))
    tool=shutil.which(a.objdump)
    if not tool: raise AuditError("objdump not found: "+a.objdump)
    run=subprocess.run([tool,"-d","-Mintel","--section=.text",str(a.exe)],capture_output=True,text=True)
    if run.returncode: raise AuditError("objdump failed: "+run.stderr[-2000:])
    starts=instruction_starts(run.stdout)
    for va in targets:
        if va not in starts:
            raise AuditError("target is not a decoded instruction start: 0x%08X"%va)
    catalog=validate_catalog(a.catalog,targets) if a.catalog else None
    report={
      "schema_version":1,
      "source":{"exe":a.exe.name,"bytes":len(data),"sha256":SHA},
      "proof":{"loop_start_va":"0x00538210","table_start_va":"0x%08X"%TABLE_START,
        "table_end_va_exclusive":"0x%08X"%TABLE_END,"table_slots":count,"null_slots":values.count(0),
        "unique_callable_targets":len(targets),
        "callsite_semantics":"load DWORD; skip NULL; CALL EAX; ESI += 4; loop while unsigned ESI < EDI",
        "loop_instruction_bytes":[{"va":"0x%08X"%va,"bytes":hexbytes} for va,hexbytes in LOOP_BYTES.items()],
        "decoded_text_instruction_starts":len(starts),"instruction_boundary_targets":len(targets)},
      "function_start_seeds":["0x%08X"%v for v in targets],
      "catalog_validation":catalog,
      "limitations":["Seeds record exact indirect-call entrypoints; they do not prove runtime API semantics.",
        "No production dispatcher registrations are emitted by this analysis.",
        "The initializer table does not close the remaining dynamic indirect-call sites."]}
    a.json_out.parent.mkdir(parents=True,exist_ok=True)
    a.md_out.parent.mkdir(parents=True,exist_ok=True)
    a.seed_json_out.parent.mkdir(parents=True,exist_ok=True)
    a.json_out.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    a.seed_json_out.write_text(json.dumps(report["function_start_seeds"],indent=2)+"\n",encoding="utf-8")
    lines=["# Stronghold HD 1.11 static initializer root audit","",
      "- PE32 SHA-256: "+SHA,
      "- Proven loop: 0x00538210; table: 0x0055231C .. 0x00552728 (exclusive)",
      "- Slots: 259; NULL slots: 1; unique callable targets: 258",
      "- Every non-NULL target is inside .text and a decoded instruction start.",
      "- The original code skips NULL, executes CALL EAX, increments the pointer by four, and loops to the fixed exclusive bound.",
      "- Seeds are passed to PCRecomp as function starts; no runtime dispatch is altered.","",
      "## Limits","",
      "- This proves source-level indirect-call entrypoints, not correctness of CRT/HLE/API behavior.",
      "- Remaining register-, object-, and indexed-table indirect calls still require independent analysis.",""]
    if catalog is not None: lines.insert(8,"- PCRecomp catalog root check: PASS (258/258).")
    a.md_out.write_text("\n".join(lines),encoding="utf-8")
    print("STATIC_INITIALIZER_ROOTS_PASS slots=%d null=%d roots=%d decoded_starts=%d catalog=%s" %
          (count,values.count(0),len(targets),len(starts),"PASS" if catalog else "NOT_CHECKED"))
    return 0

if __name__=="__main__":
    try: raise SystemExit(main())
    except (OSError,ValueError,KeyError,struct.error,json.JSONDecodeError) as e:
        raise SystemExit("STATIC_INITIALIZER_AUDIT_FAIL: "+str(e))
