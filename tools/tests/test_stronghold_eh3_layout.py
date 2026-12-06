#!/usr/bin/env python3
import importlib.util
import struct
from pathlib import Path
p=Path(__file__).resolve().parents[1]/"recon"/"audit_stronghold_eh3_layout.py"
spec=importlib.util.spec_from_file_location("eh3audit",p)
m=importlib.util.module_from_spec(spec)
assert spec and spec.loader
spec.loader.exec_module(m)
# Synthetic PE32 with one .rdata section and one EH3 FuncInfo candidate.
b=bytearray(0x600)
b[:2]=b"MZ"; struct.pack_into("<I",b,0x3c,0x80); b[0x80:0x84]=b"PE\0\0"
struct.pack_into("<HHIIIHH",b,0x84,0x14c,1,0,0,0,0xe0,0x102)
opt=0x98
struct.pack_into("<H",b,opt,0x10b)
struct.pack_into("<I",b,opt+28,0x400000)
struct.pack_into("<I",b,opt+56,0x3000)
struct.pack_into("<I",b,opt+60,0x200)
sec=opt+0xe0
b[sec:sec+8]=b".rdata\0\0"
struct.pack_into("<IIII",b,sec+8,0x400,0x1000,0x400,0x200)
off=0x220; va=0x401020
struct.pack_into("<9I",b,off,0x19930522,1,0x401100,0,0,0,0,0,0)
struct.pack_into("<2I",b,0x300,0xffffffff,0)
pe=m.parse_pe(bytes(b))
assert m.file_offset_to_va(pe,off)==va
x=m.inspect_func_info(bytes(b),pe,va)
assert x["verdict"]=="FUNC_INFO_CANDIDATE",x
# Reject malformed pointer tables.
struct.pack_into("<I",b,off+8,0x70000000)
x=m.inspect_func_info(bytes(b),m.parse_pe(bytes(b)),va)
assert x["verdict"]=="ARRAY_POINTER_REJECT",x
print("PASS: EH3 PE mapping, FuncInfo field parse and fail-closed pointer validation")
