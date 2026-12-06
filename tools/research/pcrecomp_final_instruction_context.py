#!/usr/bin/env python3
from __future__ import annotations
import argparse, json, hashlib
from pathlib import Path
from capstone import Cs, CS_ARCH_X86, CS_MODE_32

TARGETS=(0x004035D0,0x00536990)
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--pe",type=Path,required=True)
    ap.add_argument("--output",type=Path,required=True)
    a=ap.parse_args()
    data=a.pe.read_bytes()
    image_base=0x00400000
    text_rva=0x1000
    text_off=0x400
    text_size=0x2F0000
    text=data[text_off:text_off+text_size]
    md=Cs(CS_ARCH_X86,CS_MODE_32);md.detail=True
    report={"pe_sha256":hashlib.sha256(data).hexdigest(),"targets":{}}
    for target in TARGETS:
        text_va=image_base+text_rva
        rel=target-text_va
        if rel<0 or rel>=len(text): raise SystemExit(f"target outside .text: 0x{target:08X}")
        begin=max(0,rel-32);end=min(len(text),rel+48)
        rows=[]
        for ins in md.disasm(text[begin:end],text_va+begin):
            rows.append({"address":ins.address,"bytes":ins.bytes.hex(),"mnemonic":ins.mnemonic,"op_str":ins.op_str})
        report["targets"][f"0x{target:08X}"]=rows
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print(json.dumps({k:[(r["mnemonic"],r["op_str"]) for r in v] for k,v in report["targets"].items()},indent=2))
if __name__=="__main__":main()
