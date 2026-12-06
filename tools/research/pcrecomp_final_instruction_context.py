#!/usr/bin/env python3
from __future__ import annotations
import argparse, json, hashlib, struct
from pathlib import Path
from capstone import Cs, CS_ARCH_X86, CS_MODE_32

TARGETS=(0x004035D0,0x00536990)

def sections(pe: bytes):
    if len(pe) < 0x40 or pe[:2] != b"MZ":
        raise SystemExit("BAD_MZ")
    nt_off=struct.unpack_from("<I",pe,0x3C)[0]
    if nt_off > len(pe)-24 or pe[nt_off:nt_off+4] != b"PE\0\0":
        raise SystemExit("BAD_PE")
    coff=nt_off+4
    # COFF fields are not adjacent: NumberOfSections is +2, while
    # SizeOfOptionalHeader is +16. Reading two adjacent WORDs here shifted
    # the section-table address into the middle of the file header.
    nsec=struct.unpack_from("<H",pe,coff+2)[0]
    opt_size=struct.unpack_from("<H",pe,coff+16)[0]
    opt=coff+20
    if nsec == 0 or nsec > 96 or opt_size < 0x60 or opt+opt_size > len(pe):
        raise SystemExit("BAD_PE_HEADERS")
    image_base=struct.unpack_from("<I",pe,opt+28)[0]
    magic=struct.unpack_from("<H",pe,opt)[0]
    if magic != 0x10B:
        raise SystemExit(f"NOT_PE32: 0x{magic:04X}")
    sec_table=opt+opt_size
    if sec_table+nsec*40 > len(pe):
        raise SystemExit("TRUNCATED_SECTION_TABLE")
    out=[]
    for i in range(nsec):
        p=sec_table+i*40
        name=pe[p:p+8].rstrip(b"\0").decode("ascii","replace")
        vsize,vaddr,rsize,roff=struct.unpack_from("<IIII",pe,p+8)
        if roff > len(pe) or rsize > len(pe)-roff:
            raise SystemExit(f"BAD_RAW_SECTION_RANGE: {name}")
        out.append({"name":name,"rva":vaddr,"vsize":vsize,"raw_size":rsize,"raw_offset":roff})
    return image_base,out

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--pe",type=Path,required=True)
    ap.add_argument("--output",type=Path,required=True)
    a=ap.parse_args()
    data=a.pe.read_bytes()
    image_base,secs=sections(data)
    md=Cs(CS_ARCH_X86,CS_MODE_32);md.detail=True
    report={"pe_sha256":hashlib.sha256(data).hexdigest(),"image_base":image_base,"sections":secs,"targets":{}}
    for target in TARGETS:
        rva=target-image_base
        hit=None
        for sec in secs:
            span=max(sec["vsize"],sec["raw_size"])
            if sec["rva"] <= rva < sec["rva"]+span:
                hit=sec;break
        if hit is None:
            raise SystemExit(f"TARGET_NOT_IN_SECTION: 0x{target:08X}")
        rel=rva-hit["rva"]
        if rel >= hit["raw_size"]:
            raise SystemExit(f"TARGET_NOT_FILE_BACKED: 0x{target:08X}")
        raw=hit["raw_offset"]+rel
        start=max(hit["raw_offset"],raw-32)
        end=min(hit["raw_offset"]+hit["raw_size"],len(data),raw+48)
        rows=[]
        for ins in md.disasm(data[start:end],image_base+hit["rva"]+(start-hit["raw_offset"])):
            rows.append({"address":ins.address,"bytes":ins.bytes.hex(),"mnemonic":ins.mnemonic,"op_str":ins.op_str})
        report["targets"][f"0x{target:08X}"]={"section":hit["name"],"section_rva":hit["rva"],"file_offset":raw,"instructions":rows}
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print(json.dumps({k:v for k,v in report["targets"].items()},indent=2))

if __name__=="__main__":main()
