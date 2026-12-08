#!/usr/bin/env python3
"""Static SEH audit for the SHA-locked Stronghold HD PE32 executable."""
from __future__ import annotations
import argparse, hashlib, json, re, struct, subprocess, sys
from pathlib import Path

LOCKED_SHA256="90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
IMAGE_BASE=0x00400000
RDATA_RVA=0x00152000
SCOPE_TEMPLATE_VA=0x0055C314
SCOPE_DWORDS=(0xE06D7363,1,0,0,3,0x19930520,0,0)

EXPECTED={
0x00536FFF:"mov esi,0x55c314",
0x00537004:"lea edi,[ebp-0x20]",
0x00537007:"rep movs DWORD PTR es:[edi],DWORD PTR ds:[esi]",
0x00537018:"test BYTE PTR [eax],0x8",
0x0053701D:"mov DWORD PTR [ebp-0xc],0x1994000",
0x00537024:"lea eax,[ebp-0xc]",
0x00537027:"push eax",
0x00537028:"push DWORD PTR [ebp-0x10]",
0x0053702B:"push DWORD PTR [ebp-0x1c]",
0x0053702E:"push DWORD PTR [ebp-0x20]",
0x00537031:"call DWORD PTR ds:0x55211c",
0x0054CB50:"lea eax,[ebp+0x8]",
0x0054CB53:"push eax",
0x0054CB54:"push ebx",
0x0054CB55:"push 0x0",
0x0054CB57:"push DWORD PTR [ebp+0x10]",
0x0054CB5A:"call DWORD PTR ds:0x55211c",
0x00540F28:"push 0x540fa4",
0x00540F2D:"push DWORD PTR fs:0x0",
0x00540F3F:"mov DWORD PTR fs:0x0,esp",
0x00540F46:"mov eax,DWORD PTR [esp+0x30]",
0x00540F4A:"mov ebx,DWORD PTR [eax+0x8]",
0x00540F53:"mov esi,DWORD PTR [eax+0xc]",
0x00540F5B:"mov edx,DWORD PTR [esp+0x34]",
0x00540F68:"lea esi,[esi+esi*2]",
0x00540F6B:"lea ebx,[ebx+esi*4+0x10]",
0x00540F6F:"mov ecx,DWORD PTR [ebx]",
0x00540F74:"cmp DWORD PTR [ebx+0x4],0x0",
0x00540F7F:"mov eax,DWORD PTR [ebx+0x8]",
0x00540F82:"call 0x549d5d",
0x00540F8F:"call 0x549d7c",
0x00540FA4:"mov ecx,DWORD PTR [esp+0x4]",
0x00540FA8:"test DWORD PTR [ecx+0x4],0x6",
0x00540FAF:"mov eax,0x1",
0x00540FB4:"je 0x540fe9",
0x00540FB6:"mov eax,DWORD PTR [esp+0x8]",
0x00540FC5:"mov ebp,DWORD PTR [eax+0x18]",
0x00540FD1:"call 0x540f14",
0x00540FE2:"mov DWORD PTR [edx],eax",
0x00540FE4:"mov eax,0x3",
0x00540FE9:"ret",
0x00549C68:"mov ecx,DWORD PTR [esp+0x4]",
0x00549C6C:"test DWORD PTR [ecx+0x4],0x6",
0x00549C73:"mov eax,0x1",
0x00549C78:"je 0x549cac",
0x00549C7A:"mov eax,DWORD PTR [esp+0x14]",
0x00549C8C:"mov edx,DWORD PTR [eax+0x28]",
0x00549C8F:"push edx",
0x00549C90:"mov edx,DWORD PTR [eax+0x24]",
0x00549C93:"push edx",
0x00549C94:"call 0x549cad",
0x00549CA7:"mov eax,0x3",
0x00549CAC:"ret",
0x00549CAD:"push ebx",
0x00549CB0:"mov eax,DWORD PTR [esp+0x10]",
0x00549CB4:"push ebp",
0x00549CB6:"push 0xfffffffe",
0x00549CB4:"push ebp",
0x00549CB6:"push 0xfffffffe",
0x00549CB8:"push 0x549c68",
0x00549CBD:"push DWORD PTR fs:0x0",
0x00549CC4:"mov eax,ds:0x63e8c0",
0x00549CC9:"xor eax,esp",
0x00549CCB:"push eax",
0x00549CCC:"lea eax,[esp+0x4]",
0x00549CD0:"mov fs:0x0,eax",
0x00549CD6:"mov eax,DWORD PTR [esp+0x28]",
0x00549CDA:"mov ebx,DWORD PTR [eax+0x8]",
0x00549CDD:"mov esi,DWORD PTR [eax+0xc]",
0x00549CF2:"lea esi,[esi+esi*2]",
0x00549CF5:"mov ecx,DWORD PTR [ebx+esi*4]",
0x00549CFC:"mov DWORD PTR [eax+0xc],ecx",
0x00549CFF:"cmp DWORD PTR [ebx+esi*4+0x4],0x0",
0x00549D06:"push 0x101",
0x00549D0B:"mov eax,DWORD PTR [ebx+esi*4+0x8]",
0x00549D18:"call 0x549d7c",
0x00549D68:"mov DWORD PTR [ebx+0x8],ecx",
0x00549D6B:"mov DWORD PTR [ebx+0x4],eax",
0x00549D6E:"mov DWORD PTR [ebx+0xc],ebp",
0x00549D79:"ret 0x4",
0x00549D7C:"call eax",
0x0054E296:"jmp DWORD PTR ds:0x552114",
0x005371D9:"mov esi,DWORD PTR fs:0x0",
0x005371E0:"mov DWORD PTR [ebp-0x4],esi",
0x005371E3:"mov DWORD PTR [ebp-0x8],0x5371fa",
0x005371EA:"push 0x0",
0x005371EC:"push DWORD PTR [ebp+0xc]",
0x005371EF:"push DWORD PTR [ebp-0x8]",
0x005371F2:"push DWORD PTR [ebp+0x8]",
0x005371F5:"call 0x54e296",
0x005371FA:"mov eax,DWORD PTR [ebp+0xc]",
0x00537209:"mov edi,DWORD PTR fs:0x0",
0x00537210:"mov ebx,DWORD PTR [ebp-0x4]",
0x00537213:"mov DWORD PTR [ebx],edi",
0x00537215:"mov DWORD PTR fs:0x0,ebx",
0x0054103C:"push 0x0",
0x0054103E:"push 0x0",
0x00541040:"push 0x54104b",
0x00541045:"push ecx",
0x00541046:"call 0x54e296",
0x00549C4E:"push ebp",
0x00549C4F:"push 0x0",
0x00549C51:"push 0x0",
0x00549C53:"push 0x549c60",
0x00549C58:"push DWORD PTR [ebp+0x8]",
0x00549C5B:"call 0x54e296",
}

def parse_pe(data:bytes):
    if len(data)<64 or data[:2]!=b"MZ": raise ValueError("not an MZ/PE file")
    pe=struct.unpack_from("<I",data,0x3c)[0]
    if data[pe:pe+4]!=b"PE\0\0": raise ValueError("missing PE signature")
    count=struct.unpack_from("<H",data,pe+6)[0]
    osize=struct.unpack_from("<H",data,pe+20)[0]
    opt=pe+24
    if struct.unpack_from("<H",data,opt)[0]!=0x10b: raise ValueError("not PE32")
    base=struct.unpack_from("<I",data,opt+28)[0]
    table=opt+osize
    sections={}
    for i in range(count):
        off=table+40*i
        name=data[off:off+8].split(b"\0",1)[0].decode("ascii")
        vs,rva,rs,rp=struct.unpack_from("<IIII",data,off+8)
        if rp+rs>len(data): raise ValueError(f"truncated section {name}")
        sections[name]=(vs,rva,rs,rp)
    return base,sections

def read_rva(data,sections,rva,size):
    for name,(vs,base,rs,rp) in sections.items():
        if base<=rva and rva+size<=base+max(vs,rs):
            delta=rva-base
            if delta+size>rs: raise ValueError(f"RVA is not raw-backed in {name}")
            return data[rp+delta:rp+delta+size]
    raise ValueError(f"RVA 0x{rva:08X} is outside PE sections")

def parse_disassembly(text):
    found={}
    for line in text.splitlines():
        m=re.match(r"^\s*([0-9a-fA-F]+):\s*(.*)$",line)
        if not m: continue
        cols=[x.strip() for x in m.group(2).split("\t") if x.strip()]
        if cols: found[int(m.group(1),16)]=" ".join(cols[-1].lower().split())
    return found

def audit_disassembly(text,template):
    if template!=struct.pack("<8I",*SCOPE_DWORDS):
        raise ValueError("RaiseException template at 0x0055C314 changed")
    decoded=parse_disassembly(text)
    errors=[]
    for address,expected in EXPECTED.items():
        actual=decoded.get(address)
        if actual!=" ".join(expected.lower().split()):
            errors.append(f"0x{address:08X}: expected {expected!r}, got {actual!r}")
    if errors: raise ValueError("SEH instruction mismatch:\n"+"\n".join(errors))
    return {
      "raise_exception":[
        {"callsite":"0x00537031","code":"0xE06D7363","flags":"0x00000001",
         "argument_count":3,"argument_array":"[EBP-0x0C]",
         "arguments":["0x19930520 (conditional replacement 0x01994000 if [original arg1][0]&8)",
                      "original arg0 from [EBP+0x08]","original arg1 from [EBP+0x0C]"]},
        {"callsite":"0x0054CB5A","code":"[EBP+0x10]","flags":0,
         "argument_count":"EBX","argument_array":"[EBP+0x08]"}
      ],
      "handlers":[
        {"handler":"0x00540FA4","scope_helper":"0x00540F14","scope_fields":{"+8":"table pointer","+0xC":"current state"},
         "scope_entry_stride":12,"scope_entry_bias":16,"scope_table_candidate":"MSVC EH4-style: 16-byte cookie metadata header followed by 12-byte EH4_SCOPETABLE_RECORD entries (structural match; compiler version not proven)",
         "entry_fields":{"+0":"EnclosingLevel / previous try-state","+4":"FilterFunc; nonzero skips termination callback","+8":"union HandlerAddress / FinallyFunc; invoked when FilterFunc is null"},
         "exception_flags_test":"0x6 (UNWINDING | EXIT_UNWIND)","observed_return_eax":[1,3],"observed_return_dispositions":{"1":"ExceptionContinueSearch","3":"ExceptionCollidedUnwind"},
         "scope_info_source":"[record+0x14]","target_state_source":"[record+0x10]",
         "cleanup_field_source":"[record+0x0C]","saved_ebp_source":"[record+0x18]",
         "dispatcher_context_parameter":"[ESP+0x10] (4th standard handler parameter)"},
        {"handler":"0x00549C68","scope_helper":"0x00549CAD","scope_fields":{"+8":"table pointer","+0xC":"current state"},
         "scope_entry_stride":12,"scope_entry_bias":0,"scope_table_candidate":"direct pointer to EH4_SCOPETABLE_RECORD-like 12-byte entries (no 16-byte header bias)",
         "entry_fields":{"+0":"EnclosingLevel / previous try-state","+4":"FilterFunc; nonzero skips termination callback","+8":"union HandlerAddress / FinallyFunc; invoked when FilterFunc is null"},
         "exception_flags_test":"0x6 (UNWINDING | EXIT_UNWIND)","observed_return_eax":[1,3],"observed_return_dispositions":{"1":"ExceptionContinueSearch","3":"ExceptionCollidedUnwind"},
         "scope_info_source":"[context+0x24]","target_state_source":"[context+0x28]",
         "saved_ebp_source":"[context+0x10]","cookie_word":"[context-0x04]",
         "additional_stack_slot":"[ESP+0x14] (candidate pointer to the helper's registered stack record; producer at the system dispatcher boundary remains unverified)",
          "helper_registration_record_layout":{
            "record_base":"ESP_at_helper_0x549CD0 + 4 (the address written to FS:[0])",
            "-0x04":"stack cookie",
            "+0x00":"previous FS:[0] head",
            "+0x04":"handler VA 0x00549C68",
            "+0x08":"current state -2",
            "+0x0C":"scope-info argument copy",
            "+0x10":"saved EBP",
            "+0x14":"saved EDI",
            "+0x18":"saved ESI",
            "+0x1C":"saved EBX",
            "+0x20":"return address",
            "+0x24":"original scope-info argument",
            "+0x28":"original target-state argument"
          }}
      ],
      "callback_trampoline":{"setup":"0x00549D5D","indirect_call":"0x00549D7C",
         "stores":{"[EBX+4]":"callback VA","[EBX+8]":"context","[EBX+0xC]":"frame"}},
      "rtl_unwind":[
        {"callsite":"0x005371F5","target_frame":"[EBP+8]","target_ip":"[EBP-8]=0x005371FA",
         "exception_record":"[EBP+0xC]","return_value":0,
         "post_call":"clears exception flag bit 1 and restores prior FS:[0]"},
        {"callsite":"0x00541046","target_frame":"ECX","target_ip":"0x0054104B",
         "exception_record":0,"return_value":0},
        {"callsite":"0x00549C5B","target_frame":"[EBP+8]","target_ip":"0x00549C60",
         "exception_record":0,"return_value":0}
      ],
      "template_va":f"0x{SCOPE_TEMPLATE_VA:08X}",
      "template_dwords":[f"0x{x:08X}" for x in SCOPE_DWORDS],
      "limitations":[
        "Static PE code/data audit only; handlers are not dynamically invoked.",
        "Both entry triples are structurally compatible with MSVC EH4_SCOPE_TABLE_RECORD roles (EnclosingLevel, FilterFunc, HandlerAddress/FinallyFunc); Handler A includes a 16-byte EH4-style header, while Handler B is passed a direct record-array pointer. This is a structural match, not proof of compiler/runtime version.",
        "Handler B reads [ESP+0x14], beyond the documented four-parameter x86 PEXCEPTION_ROUTINE signature; its producer/private-frame meaning is unresolved and is not modelled as a formal fifth argument.",
        "The additional handler context reads at ESP+0x10 and ESP+0x14 have not yet been mapped to a complete dispatcher ABI.",
        "RaiseException and RtlUnwind remain unimplemented/unbound pending guest exception search, dispatch and unwind."
      ]
    }

def audit_executable(path,objdump="objdump"):
    if not path.is_file(): raise FileNotFoundError(path)
    digest=hashlib.sha256(path.read_bytes()).hexdigest()
    if digest!=LOCKED_SHA256: raise ValueError(f"Stronghold.exe SHA-256 mismatch: expected {LOCKED_SHA256}, got {digest}")
    data=path.read_bytes()
    image_base,sections=parse_pe(data)
    if image_base!=IMAGE_BASE or sections.get(".rdata",(0,0,0,0))[1]!=RDATA_RVA:
        raise ValueError("PE32 image base or .rdata RVA differs from source lock")
    template=read_rva(data,sections,SCOPE_TEMPLATE_VA-image_base,32)
    try: result=subprocess.run([objdump,"-d","-Mintel",str(path)],check=True,capture_output=True,text=True)
    except FileNotFoundError as e: raise RuntimeError(f"objdump not found: {objdump}") from e
    except subprocess.CalledProcessError as e: raise RuntimeError(e.stderr.strip() or "objdump failed") from e
    report=audit_disassembly(result.stdout,template)
    report["source"]={"filename":path.name,"bytes":len(data),"sha256":digest,
                      "image_base":f"0x{image_base:08X}","rdata_rva":f"0x{RDATA_RVA:08X}"}
    report["analysis"]="static audit of exact PE32 instructions and data; not dynamic SEH execution"
    return report

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable",type=Path)
    parser.add_argument("--objdump",default="objdump")
    parser.add_argument("--output",type=Path)
    args=parser.parse_args()
    try: report=audit_executable(args.executable,args.objdump)
    except (OSError,ValueError,RuntimeError,struct.error) as error:
        print(f"ERROR: {error}",file=sys.stderr); return 2
    text=json.dumps(report,indent=2,sort_keys=True)+"\n"
    if args.output:
        args.output.parent.mkdir(parents=True,exist_ok=True)
        args.output.write_text(text,encoding="utf-8")
    else: sys.stdout.write(text)
    print("STRONGHOLD_HD_SEH_HANDLER_AUDIT_PASS: exact PE32, two exception paths, two scope-walker layouts and three RtlUnwind sites")
    return 0

if __name__=="__main__":
    raise SystemExit(main())
