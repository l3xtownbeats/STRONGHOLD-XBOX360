#!/usr/bin/env python3
"""Audit the exact Stronghold HD 1.11 parallel dispatch table family.

Four adjacent arrays have 70 DWORD-strided slots each. The original PE
performs an indexed load from the function-pointer array and CALL EAX.
This tool proves the exact PE bytes, array layout, 70 concrete pointer values,
.text bounds and (when a catalog is supplied) PCRecomp function-start identity.

It does not prove that every runtime writer constrains the index at object+0x326
to 0..69. It emits only concrete table targets and changes no runtime dispatch.
"""
from __future__ import annotations
import argparse, hashlib, json, struct
from pathlib import Path

SIZE = 2_787_616
SHA = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
IMAGE_BASE = 0x00400000
TEXT = (0x00401000, 0x001507B6, 0x1000, 0x00151000)
RDATA = (0x00552000, 0x000134E0, 0x00152000, 0x00014000)
SLOTS, STRIDE = 70, 4
TABLES = (
    (0x0062AAF8, "function_pointer"),
    (0x0062AC10, "parallel_word_values_a"),
    (0x0062AD28, "parallel_word_values_b"),
    (0x0062AE40, "parallel_dword_flags"),
)
CHECKS = {
    0x0053007D: "0f bf 91 26 03 00 00",
    0x00530084: "8b 04 95 f8 aa 62 00",
    0x0053008B: "ff d0",
    0x0052FECC: "0f bf 94 31 26 03 00",
    0x0052FED4: "39 1c 95 40 ae 62 00",
    0x004FBADE: "0f b7 81 82 00 00 00",
    0x004FBAE5: "66 3d 40 00",
    0x004FBAEE: "66 8b 14 85 10 ac 62 00",
    0x004FBB71: "0f bf 91 82 00 00 00",
    0x004FBB78: "0f b7 04 95 28 ad 62 00",
    0x004FBD2C: "0f b7 04 bd 10 ac 62 00",
}

class AuditError(ValueError):
    pass

def fits(total, off, size):
    return off >= 0 and size >= 0 and off <= total and size <= total - off

class PE32:
    def __init__(self, path):
        data = path.read_bytes()
        digest = hashlib.sha256(data).hexdigest()
        if len(data) != SIZE or digest != SHA:
            raise AuditError(f"source PE mismatch: {len(data)} bytes SHA-256 {digest}")
        if data[:2] != b"MZ":
            raise AuditError("bad DOS signature")
        nt = struct.unpack_from("<I", data, 0x3c)[0]
        if not fits(len(data), nt, 24) or data[nt:nt+4] != b"PE\0\0":
            raise AuditError("bad PE signature")
        coff = nt + 4
        if struct.unpack_from("<H", data, coff)[0] != 0x14c:
            raise AuditError("PE is not i386")
        nsec = struct.unpack_from("<H", data, coff+2)[0]
        osize = struct.unpack_from("<H", data, coff+16)[0]
        opt = coff + 20
        if osize < 96 or not fits(len(data), opt, osize) or struct.unpack_from("<H",data,opt)[0] != 0x10b:
            raise AuditError("invalid PE32 optional header")
        if struct.unpack_from("<I",data,opt+28)[0] != IMAGE_BASE:
            raise AuditError("unexpected image base")
        table = opt + osize
        if not fits(len(data),table,nsec*40):
            raise AuditError("truncated section table")
        self.data, self.sections = data, {}
        for i in range(nsec):
            o=table+i*40
            name=data[o:o+8].split(b"\0",1)[0].decode("ascii")
            vs,rva,rs,ro=struct.unpack_from("<IIII",data,o+8)
            self.sections[name]=(IMAGE_BASE+rva,vs,ro,rs)
        if self.sections.get(".text") != TEXT or self.sections.get(".rdata") != RDATA:
            raise AuditError("unexpected .text/.rdata section layout")
    def read(self, va, size):
        for sva,vs,ro,rs in self.sections.values():
            delta=va-sva
            if 0 <= delta and delta+size <= rs:
                off=ro+delta
                if fits(len(self.data),off,size):
                    return self.data[off:off+size]
        raise AuditError(f"VA 0x{va:08X}+{size:#x} is not raw-backed")
    def u32(self, va):
        return struct.unpack("<I",self.read(va,4))[0]
    def u16_stride4(self, va):
        return struct.unpack("<H",self.read(va,2))[0]

def parallel_layout():
    span=SLOTS*STRIDE
    result=[]
    for i,(base,role) in enumerate(TABLES):
        nxt=TABLES[i+1][0] if i+1<len(TABLES) else None
        if nxt is not None and nxt != base+span:
            raise AuditError("parallel arrays are not exactly adjacent at 70 slots")
        result.append({"base_va":f"0x{base:08X}","role":role,"slot_count":SLOTS,
                       "stride_bytes":STRIDE,"end_va_exclusive":f"0x{base+span:08X}",
                       "next_parallel_base":None if nxt is None else f"0x{nxt:08X}"})
    return result

def targets_from_table(values, text_start, text_end):
    if len(values) != SLOTS:
        raise AuditError(f"expected exactly {SLOTS} pointer slots, got {len(values)}")
    if any(not text_start <= x < text_end for x in values):
        raise AuditError("dispatch table contains a pointer outside .text")
    return sorted(set(values))

def load_catalog(path):
    raw=path.read_bytes()
    doc=json.loads(raw)
    rows=doc.get("functions")
    if not isinstance(rows,list) or not rows:
        raise AuditError("empty PCRecomp catalog")
    starts=set()
    for r in rows:
        if r.get("entry_kind")=="start":
            x=r["address"]
            starts.add(int(x,0) if isinstance(x,str) else int(x))
    return starts,hashlib.sha256(raw).hexdigest()

def run(exe,catalog):
    pe=PE32(exe)
    for va,hexbytes in CHECKS.items():
        expected=bytes.fromhex(hexbytes)
        if pe.read(va,len(expected)) != expected:
            raise AuditError(f"instruction bytes mismatch at 0x{va:08X}")
    layout=parallel_layout()
    base=TABLES[0][0]
    values=[pe.u32(base+i*STRIDE) for i in range(SLOTS)]
    text_start=TEXT[0]; text_end=TEXT[0]+TEXT[1]
    targets=targets_from_table(values,text_start,text_end)
    catalog_sha=None
    if catalog is not None:
        starts,catalog_sha=load_catalog(catalog)
        missing=[x for x in targets if x not in starts]
        if missing:
            raise AuditError("targets absent from catalog function starts: "+", ".join(hex(x) for x in missing[:20]))
    parallel=[]
    for b,role in TABLES[1:]:
        data=[pe.u16_stride4(b+i*STRIDE) if role.startswith("parallel_word") else pe.u32(b+i*STRIDE) for i in range(SLOTS)]
        parallel.append({"base_va":f"0x{b:08X}","role":role,"entries":len(data),
                         "nonzero_entries":sum(x!=0 for x in data),
                         "first_values":data[:8],"last_values":data[-8:]})
    return {
      "schema_version":1,
      "source":{"pe32_bytes":SIZE,"pe32_sha256":SHA,"catalog_sha256":catalog_sha},
      "dispatch":{"owner_function_va":"0x0052F5F0","load_va":"0x00530084",
        "call_va":"0x0053008B","index_source":"signed WORD [object+0x326]",
        "table_base_va":f"0x{base:08X}","table_slots":SLOTS,
        "unique_callable_targets":len(targets),"duplicate_slots":SLOTS-len(targets),
        "targets":[f"0x{x:08X}" for x in targets],
        "catalog_start_validation":"NOT_CHECKED" if catalog is None else "PASS",
        "index_domain_status":"NOT_PROVEN_BY_THIS_AUDIT"},
      "parallel_layout":layout,"parallel_arrays":parallel,
      "instruction_byte_checks":[{"va":f"0x{a:08X}","bytes":b} for a,b in CHECKS.items()],
      "limitations":[
        "The pinned PE executes CALL EAX through the 70 concrete DWORD slots at 0x0062AAF8.",
        "The next three parallel arrays begin exactly 70 DWORD-strided slots apart and are read by matching indexed forms.",
        "The table has 67 unique .text function pointers; every pointer is checked against PCRecomp catalog starts when --catalog is supplied.",
        "This does not prove all runtime writers constrain [object+0x326] to 0..69; no runtime bound or dispatcher behaviour is changed."
      ]
    }

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--exe",type=Path,required=True)
    ap.add_argument("--json-out",type=Path,required=True)
    ap.add_argument("--md-out",type=Path,required=True)
    ap.add_argument("--seed-json-out",type=Path,required=True)
    ap.add_argument("--catalog",type=Path)
    a=ap.parse_args()
    report=run(a.exe,a.catalog)
    a.json_out.parent.mkdir(parents=True,exist_ok=True)
    a.md_out.parent.mkdir(parents=True,exist_ok=True)
    a.seed_json_out.parent.mkdir(parents=True,exist_ok=True)
    a.json_out.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    a.seed_json_out.write_text(json.dumps(report["dispatch"]["targets"],indent=2)+"\n",encoding="utf-8")
    lines=["# Stronghold HD 1.11 parallel dispatch-table audit","",
      f"- PE32 SHA-256: {SHA}",
      "- CALL EAX site: 0x0053008B; indexed pointer load: 0x00530084",
      "- Function-pointer array: 0x0062AAF8, 70 DWORD-strided slots, 67 unique .text targets",
      "- Parallel arrays: 0x0062AC10, 0x0062AD28, 0x0062AE40; exact 70-slot adjacency.",
      "- Catalog validation: "+report["dispatch"]["catalog_start_validation"],
      "- Producer-side index invariant for [object+0x326]: NOT PROVEN.",
      "", "Only these concrete table entries are added as static closure roots; no guest dispatch registration is emitted.", ""]
    a.md_out.write_text("\n".join(lines),encoding="utf-8")
    print("PARALLEL_DISPATCH_ROOTS_PASS slots=70 unique=%d catalog=%s index_domain=NOT_PROVEN" %
          (report["dispatch"]["unique_callable_targets"],report["dispatch"]["catalog_start_validation"]))
    return 0
if __name__=="__main__":
    try: raise SystemExit(main())
    except (OSError,ValueError,KeyError,struct.error,json.JSONDecodeError) as e:
        raise SystemExit("PARALLEL_DISPATCH_AUDIT_FAIL: "+str(e))
