#!/usr/bin/env python3
from __future__ import annotations
import argparse, json, hashlib, struct
from pathlib import Path
from capstone import Cs, CS_ARCH_X86, CS_MODE_32

TARGETS=(
    0x004035D0, 0x00530960, 0x00530A4E, 0x00536990, 0x0053F3E0,
    0x0047D010, 0x0047D05D, 0x00464600, 0x00462F00,
    0x00535706, 0x00536B14, 0x00462D30, 0x004613A0, 0x005331AB,
    0x00461210, 0x0053323C, 0x00536990,
)

def parse_pe(pe: bytes):
    """Parse PE32 headers and return bounded section metadata.

    The section table starts after SizeOfOptionalHeader from the COFF header,
    not after a hard-coded PE32 header length. All reads are checked before
    unpacking so truncated owner inputs fail with a stable diagnostic.
    """
    if len(pe) < 0x40 or pe[:2] != b"MZ":
        raise SystemExit("BAD_MZ")
    nt_off=struct.unpack_from("<I",pe,0x3C)[0]
    if nt_off > len(pe) or len(pe)-nt_off < 4+20:
        raise SystemExit("TRUNCATED_NT_HEADERS")
    if pe[nt_off:nt_off+4] != b"PE\0\0":
        raise SystemExit("BAD_PE")
    coff=nt_off+4
    machine, nsec, _, _, _, opt_size, _ = struct.unpack_from("<HHIIIHH",pe,coff)
    opt=coff+20
    if opt_size < 32 or opt > len(pe) or opt_size > len(pe)-opt:
        raise SystemExit("TRUNCATED_OPTIONAL_HEADER")
    magic=struct.unpack_from("<H",pe,opt)[0]
    if magic != 0x10B:
        raise SystemExit(f"NOT_PE32: 0x{magic:04X}")
    image_base=struct.unpack_from("<I",pe,opt+28)[0]
    sec_table=opt+opt_size
    required=nsec*40
    if required > len(pe)-sec_table:
        raise SystemExit("TRUNCATED_SECTION_TABLE")
    secs=[]
    for i in range(nsec):
        p=sec_table+i*40
        name=pe[p:p+8].rstrip(b"\0").decode("ascii","replace")
        vsize,vaddr,rsize,roff=struct.unpack_from("<IIII",pe,p+8)
        secs.append({
            "name":name,"rva":vaddr,"vsize":vsize,"raw_size":rsize,
            "raw_offset":roff,"va_start":image_base+vaddr,
            "va_end":image_base+vaddr+max(vsize,rsize),
        })
    return image_base, secs, machine, magic, opt_size, nt_off

def map_target(pe: bytes, image_base: int, secs: list[dict], target: int):
    for sec in secs:
        if sec["va_start"] <= target < sec["va_end"]:
            rel=target-sec["va_start"]
            raw=sec["raw_offset"]+rel
            if rel < sec["raw_size"] and raw < len(pe):
                return sec, raw
            return None, None
    # diagnostic alternate: target interpreted as RVA rather than VA
    rva=target
    for sec in secs:
        if sec["rva"] <= rva < sec["rva"]+max(sec["vsize"],sec["raw_size"]):
            rel=rva-sec["rva"]
            raw=sec["raw_offset"]+rel
            if rel < sec["raw_size"] and raw < len(pe):
                return sec, raw
            return None, None
    return None, None

def disassemble_context(md, pe: bytes, image_base: int, sec: dict,
                        target: int, before: int = 32, after: int = 48):
    """Decode forward from the exact VA and recover a bounded preceding stream.

    Linear decoding from an arbitrary byte before a code address can stop at an
    embedded data byte. Start the forward stream exactly at the verified target;
    separately scan candidate prelude starts and accept only a stream ending on
    that target boundary. Raw prelude bytes remain in the report either way.
    """
    sec_raw_end=min(len(pe),sec["raw_offset"]+sec["raw_size"])
    raw=sec["raw_offset"]+(target-sec["va_start"])
    if raw < sec["raw_offset"] or raw >= sec_raw_end:
        raise SystemExit(f"TARGET_NOT_FILE_BACKED: 0x{target:08X}")
    pre_start=max(sec["raw_offset"],raw-before)
    forward_end=min(sec_raw_end,raw+after)
    prelude=[]
    for candidate in range(pre_start,raw):
        address=sec["va_start"]+(candidate-sec["raw_offset"])
        stream=list(md.disasm(pe[candidate:raw],address))
        if stream and stream[-1].address+stream[-1].size==target:
            if len(stream)>len(prelude):
                prelude=stream
    forward=list(md.disasm(pe[raw:forward_end],target))
    def rows(stream):
        return [
            {"address":ins.address,"bytes":ins.bytes.hex(),
             "mnemonic":ins.mnemonic,"op_str":ins.op_str}
            for ins in stream
        ]
    return {
        "file_offset":raw,
        "pre_target_bytes":pe[pre_start:raw].hex(),
        "instructions_before_target":rows(prelude),
        "instructions_from_target":rows(forward),
        "instructions":rows(prelude)+rows(forward),
        "target_decode_status":"PASS" if forward and forward[0].address==target
                               else "NO_INSTRUCTION_AT_EXACT_TARGET",
    }

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--pe",type=Path,required=True)
    ap.add_argument("--output",type=Path,required=True)
    a=ap.parse_args()
    data=a.pe.read_bytes()
    image_base,secs,machine,magic,opt_size,nt_off=parse_pe(data)
    md=Cs(CS_ARCH_X86,CS_MODE_32);md.detail=True
    report={
        "pe_sha256":hashlib.sha256(data).hexdigest(),
        "image_base":image_base,"machine":machine,"magic":magic,
        "optional_header_size":opt_size,"nt_offset":nt_off,
        "sections":secs,"targets":{}
    }
    unresolved=[]
    for target in TARGETS:
        sec,raw=map_target(data,image_base,secs,target)
        if sec is None:
            unresolved.append(f"0x{target:08X}")
            report["targets"][f"0x{target:08X}"]={"status":"NOT_MAPPED"}
            continue
        after = 2048 if target == 0x0047D010 else (512 if target in (0x00464600, 0x00462F00, 0x00462D30, 0x004613A0, 0x005331AB, 0x00461210, 0x0053323C, 0x00536990, 0x00535706) else 96)
        context=disassemble_context(md,data,image_base,sec,target,after=after)
        report["targets"][f"0x{target:08X}"]={
            "status":"MAPPED","section":sec["name"],"section_va_start":sec["va_start"],
            **context
        }
    if unresolved:
        print("UNMAPPED_TARGETS",unresolved)
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print(json.dumps({"image_base":image_base,"sections":secs,"targets":report["targets"]},indent=2))
    if unresolved:
        print("TARGET_MAPPING_PENDING", unresolved)
if __name__=="__main__":main()
