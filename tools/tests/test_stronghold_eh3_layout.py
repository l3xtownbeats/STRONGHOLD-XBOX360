#!/usr/bin/env python3
import importlib.util
import struct
from pathlib import Path

p=Path(__file__).resolve().parents[1]/"recon"/"audit_stronghold_eh3_layout.py"
spec=importlib.util.spec_from_file_location("eh3audit",p)
m=importlib.util.module_from_spec(spec)
assert spec and spec.loader
spec.loader.exec_module(m)

# Synthetic PE32 with one .text section, FuncInfo, unwind map, try block,
# HandlerType entry, TypeDescriptor and a direct FuncInfo pointer reference.
b=bytearray(0x600)
b[:2]=b"MZ"
struct.pack_into("<I",b,0x3c,0x80)
b[0x80:0x84]=b"PE\0\0"
struct.pack_into("<HHIIIHH",b,0x84,0x14c,1,0,0,0,0xe0,0x102)
opt=0x98
struct.pack_into("<H",b,opt,0x10b)
struct.pack_into("<I",b,opt+28,0x400000)
struct.pack_into("<I",b,opt+56,0x3000)
struct.pack_into("<I",b,opt+60,0x200)
sec=opt+0xe0
b[sec:sec+8]=b".text\0\0\0"
struct.pack_into("<IIII",b,sec+8,0x400,0x1000,0x400,0x200)

off=0x220
va=0x401020
# FuncInfo: maxState=1, one try block, no IP map or ESTypeList.
struct.pack_into("<9I",b,off,0x19930522,1,0x401100,1,0x401120,0,0,0,1)
# UnwindMap: { toState=-1, action=0 }.
struct.pack_into("<2I",b,0x300,0xffffffff,0)
# TryBlockMapEntry: low=0, high=0, catchHigh=0, one handler.
struct.pack_into("<5I",b,0x320,0,0,0,1,0x401140)
# HandlerType: adjectives, typeDescriptor, catchObjOffset, handler.
struct.pack_into("<4I",b,0x340,0,0x401160,0,0x401180)
b[0x360:0x369]=b".?AVTest\0"
b[0x380:0x384]=b"CODE"
# Direct pointer reference in the synthetic .text bytes.
struct.pack_into("<I",b,0x3a0,va)

pe=m.parse_pe(bytes(b))
assert m.file_offset_to_va(pe,off)==va
x=m.inspect_func_info(bytes(b),pe,va)
assert x["verdict"]=="FUNC_INFO_CANDIDATE",x
assert x["unwind_entries"][0]["action_va"]=="0x00000000",x
assert x["try_blocks"][0]["handler_array_mapped"],x
handler=x["try_blocks"][0]["handlers"][0]
assert handler["type_descriptor_va"]=="0x00401160",handler
assert handler["type_descriptor_mapped"],handler
assert handler["handler_va"]=="0x00401180",handler
assert handler["handler_mapped"],handler
# The generated per-function EH3 stub loads FuncInfo and tail-jumps to
# the common handler. Frame-relative displacements and instruction lengths vary.
def rel32(op_va, target):
    return struct.pack("<i", target - (op_va + 5))

stub_va=0x401250
stub_off=0x450
stub=bytearray()
stub += bytes.fromhex("8b542408")                         # mov edx,[esp+8]
stub += b"\xE8" + rel32(stub_va + len(stub), 0x00534095) # __security_check_cookie
stub += b"\xB8" + struct.pack("<I", va)                  # mov eax, FuncInfo
stub += b"\xE9" + rel32(stub_va + len(stub), 0x00537223) # jmp __CxxFrameHandler3
assert len(stub) == 19
b[stub_off:stub_off+len(stub)] = stub
imm_va=stub_va + 10
stub_ok=m.eh3_handler_stub_from_xref(bytes(b),pe,va,imm_va)
assert stub_ok==stub_va,hex(stub_ok or 0)

# Second compiler variant uses disp32 LEA/MOV and a variable-size prologue.
stub2_va=0x401290
stub2_off=0x490
stub2=bytearray()
stub2 += bytes.fromhex("8b542408")
stub2 += bytes.fromhex("8d8278ffffff")                    # lea eax,[edx-0x88]
stub2 += bytes.fromhex("8b8a74ffffff")                    # mov ecx,[edx-0x8c]
stub2 += bytes.fromhex("33c8")
stub2 += b"\xE8" + rel32(stub2_va + len(stub2),0x00534095)
stub2 += b"\xB8" + struct.pack("<I",va)
stub2 += b"\xE9" + rel32(stub2_va + len(stub2),0x00537223)
b[stub2_off:stub2_off+len(stub2)] = stub2
imm2_va=stub2_va + 24
stub2_ok=m.eh3_handler_stub_from_xref(bytes(b),pe,va,imm2_va)
assert stub2_ok==stub2_va,hex(stub2_ok or 0)

# Same immediate and tail jump without a security-cookie call is not accepted.
negative=bytearray(stub2)
negative[18]=0x90
b[stub2_off:stub2_off+len(negative)] = negative
assert m.eh3_handler_stub_from_xref(bytes(b),pe,va,imm2_va) is None

# Reject malformed unwind map pointers and preserve fail-closed semantics.
struct.pack_into("<I",b,off+8,0x70000000)
x=m.inspect_func_info(bytes(b),m.parse_pe(bytes(b)),va)
assert x["verdict"]=="ARRAY_POINTER_REJECT",x
print("PASS: EH3 PE mapping, unwind/try maps, HandlerType arrays and fail-closed pointers")
