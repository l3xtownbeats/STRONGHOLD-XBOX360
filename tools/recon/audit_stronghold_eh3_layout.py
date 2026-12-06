#!/usr/bin/env python3
"""Audit the locked Stronghold HD PE32 MSVC EH3 metadata and real handler code."""
from __future__ import annotations
import argparse, hashlib, json, re, struct, subprocess
from pathlib import Path
from typing import Any

EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
EXPECTED_BYTES = 2_787_616
IMAGE_BASE = 0x00400000
FUNC_INFO_MAGIC = 0x19930522
HANDLERS = {
    "seh_handler_00540fa4": (0x00540FA4, 0x00541280),
    "seh_handler_00549c68": (0x00549C68, 0x0054A480),
}
CALL_SITES = {
    "raise_00537031": (0x00537000, 0x00537100),
    "unwind_005371f5": (0x00537180, 0x00537280),
    "unwind_00541046": (0x00541000, 0x005410C0),
    "unwind_00549c5b": (0x00549C20, 0x00549D20),
}

def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()

def parse_pe(data: bytes) -> dict[str, Any]:
    if len(data) < 0x100 or data[:2] != b"MZ":
        raise ValueError("not an MZ PE image")
    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    if pe_off + 24 > len(data) or data[pe_off:pe_off+4] != b"PE\0\0":
        raise ValueError("invalid PE signature")
    machine, nsects, _, _, _, opt_size, characteristics = struct.unpack_from("<HHIIIHH", data, pe_off + 4)
    opt = pe_off + 24
    if machine != 0x14C or opt_size < 96 or struct.unpack_from("<H", data, opt)[0] != 0x10B:
        raise ValueError("expected PE32/i386")
    image_base = struct.unpack_from("<I", data, opt + 28)[0]
    size_image = struct.unpack_from("<I", data, opt + 56)[0]
    size_headers = struct.unpack_from("<I", data, opt + 60)[0]
    sect_off = opt + opt_size
    sections = []
    for i in range(nsects):
        off = sect_off + i * 40
        if off + 40 > len(data):
            raise ValueError("truncated section table")
        name = data[off:off+8].split(b"\0",1)[0].decode("ascii","replace")
        virtual_size, virtual_address, raw_size, raw_ptr = struct.unpack_from("<IIII", data, off + 8)
        sections.append({"name":name,"virtual_size":virtual_size,"virtual_address":virtual_address,
                         "raw_size":raw_size,"raw_ptr":raw_ptr})
    return {"pe_offset":pe_off,"image_base":image_base,"size_image":size_image,
            "size_headers":size_headers,"sections":sections,
            "machine":machine,"characteristics":characteristics}

def file_offset_to_va(pe: dict[str, Any], off: int) -> int | None:
    if off < pe["size_headers"]:
        return pe["image_base"] + off
    for s in pe["sections"]:
        if s["raw_ptr"] <= off < s["raw_ptr"] + s["raw_size"]:
            return pe["image_base"] + s["virtual_address"] + (off - s["raw_ptr"])
    return None

def va_to_file_offset(pe: dict[str, Any], va: int, size: int, data_len: int) -> int | None:
    rva = va - pe["image_base"]
    if rva < 0 or rva + size > pe["size_image"]:
        return None
    if rva < pe["size_headers"]:
        off = rva
        return off if off + size <= min(pe["size_headers"], data_len) else None
    for s in pe["sections"]:
        extent = max(s["virtual_size"], s["raw_size"])
        if s["virtual_address"] <= rva and rva + size <= s["virtual_address"] + extent:
            off = s["raw_ptr"] + (rva - s["virtual_address"])
            return off if off + size <= s["raw_ptr"] + s["raw_size"] and off + size <= data_len else None
    return None

def read_dwords(data: bytes, off: int, count: int) -> list[int]:
    if off < 0 or off + count*4 > len(data):
        raise ValueError("dword array outside file")
    return list(struct.unpack_from("<" + "I"*count, data, off))

def eh3_handler_stub_from_xref(data: bytes, pe: dict[str, Any],
                              func_info_va: int, immediate_va: int) -> int | None:
    """Recognize a generated EH3 handler stub using its actual control-flow bytes.

    The compiler varies frame-relative LEA/MOV displacements and may emit
    multiple GS-cookie checks. We therefore locate the first stack-argument
    load, require a call to the pinned security-cookie helper, then verify the
    exact MOV EAX, FuncInfo immediate and tail JMP to the common EH3 handler.
    """
    mov_off = va_to_file_offset(pe, immediate_va - 1, 10, len(data))
    if mov_off is None:
        return None
    if data[mov_off] != 0xB8 or struct.unpack_from("<I", data, mov_off + 1)[0] != func_info_va:
        return None
    if data[mov_off + 5] != 0xE9:
        return None
    jmp_va = immediate_va + 4
    jmp_disp = struct.unpack_from("<i", data, mov_off + 6)[0]
    if jmp_va + 5 + jmp_disp != 0x00537223:
        return None

    window_start = max(0, mov_off - 0x100)
    stack_arg_pattern = bytes.fromhex("8b542408")
    starts = []
    pos = data.find(stack_arg_pattern, window_start, mov_off)
    while pos >= 0:
        starts.append(pos)
        pos = data.find(stack_arg_pattern, pos + 1, mov_off)
    verified = []
    for stub_off in starts:
        stub_va = file_offset_to_va(pe, stub_off)
        if stub_va is None:
            continue
        # A neighbouring earlier handler may lie within the search window.
        # Reject a candidate that starts before another complete
        # MOV EAX, imm32; JMP common-handler terminator.
        prior_handler_stub = False
        for k in range(stub_off, max(stub_off, mov_off - 9)):
            if data[k] == 0xB8 and data[k + 5] == 0xE9:
                prior_func_info = struct.unpack_from("<I", data, k + 1)[0]
                prior_jump_va = file_offset_to_va(pe, k + 5)
                if prior_jump_va is not None:
                    prior_disp = struct.unpack_from("<i", data, k + 6)[0]
                    if prior_jump_va + 5 + prior_disp == 0x00537223:
                        prior_handler_stub = True
                        break
        if prior_handler_stub:
            continue
        cookie_calls = []
        q = data.find(b"\xE8", stub_off + 4, mov_off)
        while q >= 0:
            call_va = file_offset_to_va(pe, q)
            if call_va is not None and q + 5 <= mov_off:
                rel = struct.unpack_from("<i", data, q + 1)[0]
                if call_va + 5 + rel == 0x00534095:
                    cookie_calls.append(q)
            q = data.find(b"\xE8", q + 1, mov_off)
        if cookie_calls:
            verified.append((stub_va, stub_off))
    if not verified:
        return None
    # The nearest preceding argument-load that owns a checked cookie call is
    # the compiler-generated handler entry; older candidates may belong to a
    # preceding neighbouring funclet body.
    verified.sort(key=lambda row: row[1])
    return verified[-1][0]

def inspect_func_info(data: bytes, pe: dict[str, Any], va: int) -> dict[str, Any]:
    off = va_to_file_offset(pe, va, 36, len(data))
    if off is None:
        return {"va":f"0x{va:08X}","mapped":False}
    words = read_dwords(data, off, 9)
    magic,max_state_raw,unwind_va,try_count,try_va,ip_count,ip_va,estype_va,eh_flags = words
    max_state = struct.unpack("<i", struct.pack("<I", max_state_raw))[0]
    candidate = {
        "va":f"0x{va:08X}","file_offset":off,"magic":f"0x{magic:08X}",
        "max_state":max_state,"unwind_map_va":f"0x{unwind_va:08X}",
        "try_block_count":try_count,"try_block_map_va":f"0x{try_va:08X}",
        "ip_map_count":ip_count,"ip_map_va":f"0x{ip_va:08X}",
        "estype_list_va":f"0x{estype_va:08X}","eh_flags":eh_flags,
    }
    if magic != FUNC_INFO_MAGIC:
        candidate["verdict"]="MAGIC_MISMATCH"
        return candidate
    if max_state < -1 or max_state > 512 or try_count > 256 or ip_count > 4096 or eh_flags & ~3:
        candidate["verdict"]="BOUNDS_OR_FLAGS_REJECT"
        return candidate
    unwind_count = max(0,max_state)
    unwind_off = va_to_file_offset(pe,unwind_va,unwind_count*8,len(data)) if unwind_count else None
    try_off = va_to_file_offset(pe,try_va,try_count*20,len(data)) if try_count else None
    ip_off = va_to_file_offset(pe,ip_va,ip_count*8,len(data)) if ip_count else None
    estype_off = va_to_file_offset(pe,estype_va,8,len(data)) if estype_va else None
    candidate["unwind_map_mapped"] = (unwind_count == 0 and unwind_va == 0) or unwind_off is not None
    candidate["try_map_mapped"] = (try_count == 0 and try_va == 0) or try_off is not None
    candidate["ip_map_mapped"] = (ip_count == 0 and ip_va == 0) or ip_off is not None
    candidate["estype_pair_mapped"] = estype_va == 0 or estype_off is not None
    candidate["verdict"] = "FUNC_INFO_CANDIDATE" if all(candidate[k] for k in (
        "unwind_map_mapped","try_map_mapped","ip_map_mapped","estype_pair_mapped")) else "ARRAY_POINTER_REJECT"
    if unwind_off is not None and unwind_count:
        rows=[]
        for i in range(unwind_count):
            to_state, action = read_dwords(data, unwind_off+i*8, 2)
            rows.append({"index":i,"to_state":struct.unpack("<i",struct.pack("<I",to_state))[0],
                         "action_va":f"0x{action:08X}",
                         "action_mapped":action==0 or va_to_file_offset(pe,action,1,len(data)) is not None})
        candidate["unwind_entries"]=rows
    if try_off is not None and try_count:
        rows=[]
        for i in range(try_count):
            v=read_dwords(data,try_off+i*20,5)
            row={"index":i,"try_low":struct.unpack("<i",struct.pack("<I",v[0]))[0],
                 "try_high":struct.unpack("<i",struct.pack("<I",v[1]))[0],
                 "catch_high":struct.unpack("<i",struct.pack("<I",v[2]))[0],
                 "catch_count":v[3],"handler_array_va":f"0x{v[4]:08X}"}
            h_off=va_to_file_offset(pe,v[4],v[3]*16,len(data)) if v[3] else None
            row["handler_array_mapped"]=(v[3]==0 and v[4]==0) or h_off is not None
            if h_off is not None and v[3]:
                handlers=[]
                for n in range(v[3]):
                    hv=read_dwords(data,h_off+n*16,4)
                    handlers.append({
                        "index":n,"adjectives":hv[0],
                        "type_descriptor_va":f"0x{hv[1]:08X}",
                        "catch_object_offset":struct.unpack("<i",struct.pack("<I",hv[2]))[0],
                        "handler_va":f"0x{hv[3]:08X}",
                        "type_descriptor_mapped":va_to_file_offset(pe,hv[1],9,len(data)) is not None,
                        "handler_mapped":hv[3]==0 or va_to_file_offset(pe,hv[3],1,len(data)) is not None
                    })
                row["handlers"]=handlers
            rows.append(row)
        candidate["try_blocks"]=rows
    return candidate

def run_objdump(exe: Path, start: int, stop: int) -> str:
    p=subprocess.run(["objdump","-d","-Mintel",f"--start-address=0x{start:08X}",
                      f"--stop-address=0x{stop:08X}",str(exe)],
                     capture_output=True,text=True,check=False)
    if p.returncode:
        raise RuntimeError(p.stderr[-2000:])
    lines=[]
    for line in p.stdout.splitlines():
        if re.match(r"^\s*[0-9a-f]+:",line):
            lines.append(line)
    return "\n".join(lines)

def main() -> int:
    ap=argparse.ArgumentParser()
    ap.add_argument("--exe",type=Path,required=True)
    ap.add_argument("--output",type=Path,required=True)
    ap.add_argument("--disassembly",type=Path,required=True)
    a=ap.parse_args()
    data=a.exe.read_bytes()
    digest=sha256(data)
    if len(data)!=EXPECTED_BYTES or digest!=EXPECTED_SHA256:
        raise SystemExit(f"HD_PE_LOCK_FAIL bytes={len(data)} sha256={digest}")
    pe=parse_pe(data)
    magic=b"\x22\x05\x93\x19"
    candidates=[]
    pos=0
    while True:
        pos=data.find(magic,pos)
        if pos<0:break
        va=file_offset_to_va(pe,pos)
        if va is not None:
            candidates.append(inspect_func_info(data,pe,va))
        pos+=1
    dis={}
    fixed_ranges={**HANDLERS,**CALL_SITES,
      "seh_shared_helper_00540f14":(0x00540F14,0x00541000),
      "vc8_cxx_funclet_cluster_0054e200":(0x0054E200,0x0054E760),
      "msvc_cxx_frame_handler_00537223":(0x00537223,0x00537800),
      "eh3_cleanup_target_00532cd3":(0x00532CD3,0x00532D80),
      "eh3_cleanup_target_005330ae":(0x005330AE,0x00533160),
      "eh3_cleanup_target_00462670":(0x00462670,0x00462780)}
    for name,(start,stop) in fixed_ranges.items():
        dis[name]=run_objdump(a.exe,start,stop)

    text_section=next((x for x in pe["sections"] if x["name"]==".text"),None)
    text_bytes=(data[text_section["raw_ptr"]:text_section["raw_ptr"]+text_section["raw_size"]]
                if text_section else b"")
    for item in candidates:
        if item.get("verdict")!="FUNC_INFO_CANDIDATE":
            continue
        va=int(item["va"],16)
        needle=struct.pack("<I",va)
        refs=[]
        at=0
        while True:
            at=text_bytes.find(needle,at)
            if at<0:break
            refs.append(f"0x{pe['image_base']+text_section['virtual_address']+at:08X}")
            at+=1
            if len(refs)>=64:break
        item["direct_text_xrefs"]=refs
        func_info_va = int(item["va"],16)
        verified_stubs = sorted({
            stub_va
            for immediate_va in refs
            if (stub_va := eh3_handler_stub_from_xref(
                data, pe, func_info_va, int(immediate_va,16))) is not None
        })
        item["verified_frame_handler_stub_vas"] = [
            f"0x{x:08X}" for x in verified_stubs
        ]

    handler_stub_vas=sorted({
        int(stub,16)
        for item in candidates
        for stub in item.get("verified_frame_handler_stub_vas",[])
    })
    action_vas=sorted({
        int(row["action_va"],16)
        for item in candidates if item.get("verdict")=="FUNC_INFO_CANDIDATE"
        for row in item.get("unwind_entries",[])
        if int(row["action_va"],16)!=0 and row.get("action_mapped")
    })
    action_disassembly={}
    for va in action_vas:
        action_disassembly[f"0x{va:08X}"]=run_objdump(a.exe,va,va+0x50)
    funclet_jump_targets=set()
    for body in action_disassembly.values():
        for target_text in re.findall(r"\\bjmp\\s+0x([0-9a-fA-F]+)",body):
            target=int(target_text,16)
            if target != 0x00537223 and va_to_file_offset(pe,target,1,len(data)) is not None:
                funclet_jump_targets.add(target)
    for name,body in action_disassembly.items():
        dis["eh3_action_"+name[2:]]=body

    a.disassembly.parent.mkdir(parents=True,exist_ok=True)
    a.disassembly.write_text("\n\n".join(
        f"===== {name} =====\n{body}" for name,body in dis.items()),encoding="utf-8")
    report={
      "schema":1,"source":{"bytes":len(data),"sha256":digest,"machine":f"0x{pe['machine']:04X}",
      "image_base":f"0x{pe['image_base']:08X}","size_image":pe["size_image"]},
      "sections":pe["sections"],
      "func_info_magic_hits":len(candidates),
      "valid_func_info_candidates":sum(x.get("verdict")=="FUNC_INFO_CANDIDATE" for x in candidates),
      "mapped_unwind_action_count":len(action_vas),
      "unwind_action_vas":[f"0x{x:08X}" for x in action_vas],
      "verified_frame_handler_stub_count":len(handler_stub_vas),
      "verified_frame_handler_stub_vas":[f"0x{x:08X}" for x in handler_stub_vas],
      "funclet_jump_target_count":len(funclet_jump_targets),
      "funclet_jump_target_vas":[f"0x{x:08X}" for x in sorted(funclet_jump_targets)],
      "func_info_candidates":candidates,
      "disassembly_file":a.disassembly.name,
      "disassembly_sha256":sha256(a.disassembly.read_bytes()),
      "handlers":{name:{"start":f"0x{span[0]:08X}","stop":f"0x{span[1]:08X}",
                         "instruction_lines":len(dis[name].splitlines())}
                  for name,span in HANDLERS.items()},
      "call_sites":{name:{"start":f"0x{span[0]:08X}","stop":f"0x{span[1]:08X}",
                           "instruction_lines":len(dis[name].splitlines())}
                    for name,span in CALL_SITES.items()},
      "acceptance":"STATIC_HANDLER_AND_EH3_METADATA_AUDIT_ONLY; no funclet execution or runtime promotion."
    }
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print(json.dumps({"sha256":digest,"func_info_magic_hits":len(candidates),
      "mapped_candidates":sum(x.get("verdict")=="FUNC_INFO_CANDIDATE" for x in candidates),
      "handler_lines":{k:v["instruction_lines"] for k,v in report["handlers"].items()}},sort_keys=True))
    return 0

if __name__=="__main__":raise SystemExit(main())
