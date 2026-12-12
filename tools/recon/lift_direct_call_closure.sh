set -euo pipefail
mkdir -p build/closure
python - <<'PY'
import hashlib, importlib.util, json, os, re, sys
from collections import Counter
from pathlib import Path
import pefile

root = Path.cwd()
exe = Path(os.environ["RUNNER_TEMP"]) / "stronghold-hd-pe32" / "Stronghold.exe"
catalog_path = Path("build/closure/catalog/functions.json")
catalog = json.loads(catalog_path.read_text(encoding="utf-8"))
rows = catalog["functions"]
by_va = {
    int(r["address"]): r for r in rows
    if r.get("entry_kind") in {"start", "alias"}
}
catalog_aliases = {
    int(r["address"]): r for r in rows if r.get("entry_kind") == "alias"
}
startup_seeds = (0x005394D4, 0x00548079, 0x005392F4, 0x00530960)
# Xenia full-closure run 48312993803 reached this exact PE32 delay-load thunk
# from translated dispatch VA 0x00547F44. The thunk was a CFG "start" row but
# absent from the static roots, so the dispatcher correctly stopped with
# STRONGHOLD_X86_STATUS_UNSUPPORTED (0xE0000003). Seed only this observed target.
# Xenia run 48372471830 reached a callback pointer returned by the CRT/FLS helper
# 0x0053EE07. The pointer is a 10-byte this-adjustor thunk at 0x00551784;
# its byte-exact unconditional JMP targets the independently recovered function
# 0x00458150. Direct-call closure does not follow JMP edges, so seed both starts.
runtime_dispatch_seeds = (
    0x0054E201, 0x0054E226, 0x00550E66, 0x004D3FA0,
    0x00551784, 0x00458150, 0x00551770, 0x00551760, 0x004548A0, 0x00551750,
    0x00551740, 0x00408750, 0x004083A0, 0x00551730, 0x00551720, 0x00551710, 0x00551700, 0x005516F0,
    0x005516E0, 0x005516D0, 0x005516C0, 0x005516B0, 0x005516A0, 0x00551690, 0x00551680, 0x00551670, 0x00551660, 0x00551650, 0x00551640, 0x00551630, 0x00551620, 0x00551610, 0x0043DEA0, 0x00551600, 0x0043FBC0, 0x005515F0, 0x005515E0, 0x005515D0, 0x005515C0, 0x005515B0, 0x00551590, 0x005515A0, 0x00551580, 0x00551570, 0x0045B560,
)
# 0x0053F3E0 is the directly-installed CRT local SEH handler pushed at 0x0053F384.
# It is not a CALL target, so direct-call closure alone cannot discover it.
seh_handler_seeds = (0x0053F3E0, 0x00540FA4, 0x00549C68)
eh3_seed_manifest = json.loads(Path(
    "tools/recon/stronghold_hd_eh3_seed_functions.json"
).read_text(encoding="utf-8"))
if eh3_seed_manifest.get("input", {}).get("executable_sha256") != hashlib.sha256(exe.read_bytes()).hexdigest():
    raise SystemExit("EH3_SEED_FAIL: source PE hash mismatch")
eh3_funclet_seeds = tuple(
    int(row["va"], 16) for row in eh3_seed_manifest.get("seeds", [])
)
if len(eh3_funclet_seeds) != eh3_seed_manifest.get("counts", {}).get("total"):
    raise SystemExit("EH3_SEED_FAIL: manifest count mismatch")
if len(set(eh3_funclet_seeds)) != len(eh3_funclet_seeds):
    raise SystemExit("EH3_SEED_FAIL: duplicate seed address")
crt_seed_manifest = json.loads(Path(
    "tools/recon/stronghold_hd_crt_seed_functions.json"
).read_text(encoding="utf-8"))
if crt_seed_manifest.get("input", {}).get("executable_sha256") != hashlib.sha256(exe.read_bytes()).hexdigest():
    raise SystemExit("CRT_SEED_FAIL: source PE hash mismatch")
shared_epilog_manifest = json.loads(Path(
    "tools/recon/stronghold_hd_shared_epilog_aliases.json"
).read_text(encoding="utf-8"))
if shared_epilog_manifest.get("input", {}).get("executable_sha256") != hashlib.sha256(exe.read_bytes()).hexdigest():
    raise SystemExit("SHARED_EPILOG_ALIAS_FAIL: source PE hash mismatch")
shared_block_manifest = json.loads(Path(
    "tools/recon/stronghold_hd_shared_block_aliases.json"
).read_text(encoding="utf-8"))
if shared_block_manifest.get("input", {}).get("executable_sha256") != hashlib.sha256(exe.read_bytes()).hexdigest():
    raise SystemExit("SHARED_BLOCK_ALIAS_FAIL: source PE hash mismatch")
crt_seed_rows = crt_seed_manifest.get("seeds", [])
crt_seed_vas = tuple(int(row["va"], 16) for row in crt_seed_rows)
shared_epilog_rows = shared_epilog_manifest.get("seeds", [])
shared_epilog_vas = tuple(int(row["va"], 16) for row in shared_epilog_rows)
expected_shared_epilog_vas = (
    0x00542891, 0x00544DA1, 0x0054841C,
    0x00536B14, 0x00536B1C, 0x00536B28, 0x00536B3C,
    0x00536CB0, 0x00536CB8, 0x00536CC8, 0x00536CDC,
)
if shared_epilog_vas != expected_shared_epilog_vas:
    raise SystemExit("SHARED_EPILOG_ALIAS_FAIL: unexpected alias VA order")
if len(set(shared_epilog_vas)) != len(shared_epilog_vas):
    raise SystemExit("SHARED_EPILOG_ALIAS_FAIL: duplicate alias VA")

shared_block_rows = shared_block_manifest.get("seeds", [])
shared_block_vas = tuple(int(row["va"], 16) for row in shared_block_rows)
expected_shared_block_vas = (
    0x0054841C, 0x0054841E, 0x00540B38, 0x0053E9BC, 0x0053E9C3, 0x0053ECFD,
    0x0053E9CA, 0x0053986E, 0x0053EB00, 0x0053EB12, 0x0053EB22,
    0x0053EB41, 0x0053EB44, 0x0053EB4E, 0x0053EB5A, 0x0053EB5D,
    0x00534413, 0x00548EA2, 0x005485F8, 0x005485CA, 0x005427E2, 0x00542CF6,
)
if shared_block_vas != expected_shared_block_vas:
    raise SystemExit("SHARED_BLOCK_ALIAS_FAIL: unexpected block alias VA order")
if len(set(shared_block_vas)) != len(shared_block_vas):
    raise SystemExit("SHARED_BLOCK_ALIAS_FAIL: duplicate block alias VA")
crt_fallback_seed = next(
    (row for row in crt_seed_rows
     if row.get("kind") == "CRT_FLSALLOC_TLS_FALLBACK_THUNK"), None
)
crt_init_rows = [
    row for row in crt_seed_rows
    if row.get("kind") == "CRT_INIT_ARRAY_FUNCTION"
]
crt_cleanup_rows = [
    row for row in crt_seed_rows
    if row.get("kind") == "CRT_CRITICAL_SECTION_CLEANUP_FUNCLET"
]
crt_init_table = crt_seed_manifest.get("crt_init_table", {})
crt_init_table_va = int(crt_init_table.get("va", "0"), 16)
crt_init_table_values = tuple(
    int(value, 16) for value in crt_init_table.get("entries", [])
)
expected_crt_init_vas = (
    0x00534337, 0x0053BFCA, 0x0053ED06,
    0x0054042A, 0x00548F12, 0x00547BAD,
)
expected_crt_cleanup_vas = (0x00542897,)
if crt_fallback_seed is None:
    raise SystemExit("CRT_SEED_FAIL: missing FlsAlloc fallback thunk")
if tuple(int(row["va"], 16) for row in crt_init_rows) != expected_crt_init_vas:
    raise SystemExit("CRT_SEED_FAIL: CRT initializer seed order/address mismatch")
if tuple(int(row["va"], 16) for row in crt_cleanup_rows) != expected_crt_cleanup_vas:
    raise SystemExit("CRT_SEED_FAIL: CRT cleanup funclet seed order/address mismatch")
if crt_init_table_values != (0, *expected_crt_init_vas):
    raise SystemExit("CRT_SEED_FAIL: .CRT$XIA table manifest mismatch")
if crt_seed_vas != (0x0053EE75, *expected_crt_init_vas, *expected_crt_cleanup_vas):
    raise SystemExit("CRT_SEED_FAIL: unexpected CRT indirect-root set")
if len(set(crt_seed_vas)) != len(crt_seed_vas):
    raise SystemExit("CRT_SEED_FAIL: duplicate seed address")

init_pe = pefile.PE(str(exe), fast_load=True)
init_image_base = int(init_pe.OPTIONAL_HEADER.ImageBase)

# The Stronghold CRT startup also walks a second, runtime-driven C++ initializer
# table. Its first indirect CALL target was the latest full-closure Xenia fault.
# Treat the complete PE table as one independently audited function-root set,
# not as another delay-load thunk.
cpp_init_table = crt_seed_manifest.get("cpp_init_table", {})
if (
        cpp_init_table.get("schema") != 1 or
        cpp_init_table.get("table_start_va") != "0x0055231C" or
        cpp_init_table.get("first_callable_slot_va") != "0x00552320" or
        cpp_init_table.get("end_exclusive_va") != "0x00552728" or
        cpp_init_table.get("pointer_size_bytes") != 4 or
        cpp_init_table.get("slot_count") != 259 or
        cpp_init_table.get("target_count") != 258 or
        cpp_init_table.get("table_bytes_sha256") != "f3855469de7f8df92253aad86c6e5c21b215b4f2bac70921ec0ad3c4f06fb03c"
):
    raise SystemExit("CRT_CPP_INIT_TABLE_FAIL: locked C++ initializer table manifest mismatch")
cpp_table_start = int(cpp_init_table["table_start_va"], 16)
cpp_table_end = int(cpp_init_table["end_exclusive_va"], 16)
cpp_table_size = cpp_table_end - cpp_table_start
cpp_table_bytes = init_pe.get_data(cpp_table_start - init_image_base, cpp_table_size)
if len(cpp_table_bytes) != cpp_table_size or hashlib.sha256(cpp_table_bytes).hexdigest() != cpp_init_table["table_bytes_sha256"]:
    raise SystemExit("CRT_CPP_INIT_TABLE_FAIL: exact PE table bytes/hash mismatch")
cpp_table_values = tuple(
    int.from_bytes(cpp_table_bytes[offset:offset + 4], "little")
    for offset in range(0, len(cpp_table_bytes), 4)
)
if (
        len(cpp_table_values) != int(cpp_init_table["slot_count"]) or
        tuple(cpp_table_values[1:]) != tuple(int(va, 16) for va in cpp_init_table.get("target_vas", [])) or
        cpp_table_values[0] != 0 or
        any(value == 0 for value in cpp_table_values[1:]) or
        len(set(cpp_table_values[1:])) != int(cpp_init_table["target_count"])
):
    raise SystemExit("CRT_CPP_INIT_TABLE_FAIL: pointer-slot contents/targets mismatch")
crt_cpp_init_vas = tuple(cpp_table_values[1:])
if len(crt_cpp_init_vas) != 258:
    raise SystemExit("CRT_CPP_INIT_TABLE_FAIL: expected exactly 258 unique callable roots")

text_sections = [
    section for section in init_pe.sections
    if bytes(section.Name).split(bytes([0]), 1)[0] == b".text"
]
if len(text_sections) != 1:
    raise SystemExit("CRT_CPP_INIT_TABLE_FAIL: expected one PE .text section")
text_start = init_image_base + int(text_sections[0].VirtualAddress)
text_end = text_start + max(int(text_sections[0].Misc_VirtualSize), int(text_sections[0].SizeOfRawData))
for cpp_va in crt_cpp_init_vas:
    cpp_row = by_va.get(cpp_va)
    if (
            cpp_row is None or
            cpp_row.get("entry_kind") != "start" or
            int(cpp_row.get("size", 0)) <= 0 or
            int(cpp_row.get("end", 0)) <= cpp_va or
            int(cpp_row.get("num_instructions", 0)) <= 0 or
            not (text_start <= cpp_va < text_end)
    ):
        raise SystemExit(f"CRT_CPP_INIT_TABLE_FAIL: target is not a recovered PE function start 0x{cpp_va:08X}")
    first_instruction = next(
        (
            instruction
            for block in cpp_row.get("blocks", [])
            for instruction in block.get("instructions", [])
            if int(instruction.get("address", -1)) == cpp_va
        ),
        None,
    )
    if first_instruction is None:
        raise SystemExit(f"CRT_CPP_INIT_TABLE_FAIL: catalog has no entry instruction 0x{cpp_va:08X}")
    first_bytes = bytes.fromhex(first_instruction.get("bytes", ""))
    if not first_bytes or init_pe.get_data(cpp_va - init_image_base, len(first_bytes)) != first_bytes:
        raise SystemExit(f"CRT_CPP_INIT_TABLE_FAIL: target entry bytes differ from PE 0x{cpp_va:08X}")

for instruction in cpp_init_table.get("dispatch_loop", {}).get("instructions", []):
    instruction_va = int(instruction["va"], 16)
    expected_bytes = bytes.fromhex(instruction["bytes"])
    actual_bytes = init_pe.get_data(instruction_va - init_image_base, len(expected_bytes))
    if actual_bytes != expected_bytes:
        raise SystemExit(f"CRT_CPP_INIT_TABLE_FAIL: dispatch-loop instruction mismatch 0x{instruction_va:08X}")
entry_call_va = int(cpp_init_table.get("dispatch_loop", {}).get("entry_call_va", "0"), 16)
entry_call_bytes = init_pe.get_data(entry_call_va - init_image_base, 5)
if entry_call_bytes != bytes.fromhex("e889edffff"):
    raise SystemExit("CRT_CPP_INIT_TABLE_FAIL: observed startup entry call mismatch")
print("CRT_CPP_INIT_TABLE_PE_CATALOG_PASS slots=259 roots=258")

# Byte-exact audit of both runtime-observed delay-load thunks before admitting
# them as roots. Each is a distinct 37-byte function start; neither is guessed.
runtime_dispatch_root_specs = {
    0x0054E201: {
        "instructions": [
            (0x0054E201, "6892175300", "push"),
            (0x0054E206, "ff3590206401", "push"),
            (0x0054E20C, "68e8fd6300", "push"),
            (0x0054E211, "688c285600", "push"),
            (0x0054E216, "6858c05500", "push"),
            (0x0054E21B, "e81d34feff", "call"),
            (0x0054E220, "ff25e8fd6300", "jmp"),
        ],
        "bytes": "6892175300ff359020640168e8fd6300688c2856006858c05500e81d34feffff25e8fd6300",
    },
    0x0054E226: {
        "instructions": [
            (0x0054E226, "68cf175300", "push"),
            (0x0054E22B, "ff358c206401", "push"),
            (0x0054E231, "68f0fd6300", "push"),
            (0x0054E236, "68a4285600", "push"),
            (0x0054E23B, "6858c05500", "push"),
            (0x0054E240, "e8f833feff", "call"),
            (0x0054E245, "ff25f0fd6300", "jmp"),
        ],
        "bytes": "68cf175300ff358c20640168f0fd630068a42856006858c05500e8f833feffff25f0fd6300",
    },
    # This TLS-resolved function pointer is admitted only after the runtime target,
    # CFG function-start identity, and every original PE instruction byte agree.
    # Xenia run 48341233303: the PE32 TLS resolver at 0x0053ED90 calls TlsGetValue
    # at 0x0053EDB4 and then executes CALL EAX at 0x0053EDB6. The observed
    # returned function pointer is this catalog-confirmed 22-byte function start.
    0x00550E66: {
        "instructions": [
            (0x00550E66, "b9e0146401", "mov"),
            (0x00550E6B, "e8ea1dfeff", "call"),
            (0x00550E70, "687a175500", "push"),
            (0x00550E75, "e82835feff", "call"),
            (0x00550E7A, "59", "pop"),
            (0x00550E7B, "c3", "ret"),
        ],
        "bytes": "b9e0146401e8ea1dfeff687a175500e82835feff59c3",
    },
    # Run 48352646253 reached this function by the tail JMP in CRT initializer
    # 0x00550E20. Direct-call closure does not infer a function reached by JMP.
    0x004D3FA0: {
        "instructions": [
            (0x004D3FA0, "8bd1", "mov"),
            (0x004D3FA2, "e81918ffff", "call"),
            (0x004D3FA7, "8bc2", "mov"),
            (0x004D3FA9, "c3", "ret"),
        ],
        "bytes": "8bd1e81918ffff8bc2c3",
        "tailcall_evidence": {
            "host_va": 0x00550E20,
            "site_va": 0x00550E25,
            "bytes": "e97631f8ff",
            "mnemonic": "jmp",
            "target_va": 0x004D3FA0,
        },
    },
    # Run 48372471830: the CRT callback helper returns this exact thunk in EAX.
    # It is a 10-byte start entry whose CFG row also carries the tail-JMP body;
    # audit only instructions in this root's own [VA, VA+size) span.
    0x00551784: {
        "instructions": [
            (0x00551784, "b904156401", "mov"),
            (0x00551789, "e9c269f0ff", "jmp"),
        ],
        "bytes": "b904156401e9c269f0ff",
        "indirect_call_evidence": {
            "host_va": 0x0053EE07,
            "site_va": 0x0053EE69,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x0053EE33,
            "pointer_load_bytes": "8b80fc010000",
            "pointer_load_mnemonic": "mov",
        },
    },
    # The preceding thunk's unconditional E9 branch lands here. This complete
    # 76-byte function is separately seeded because the direct-call lifter does
    # not infer function targets reached through JMP.
    0x00458150: {
        "instructions": [
            (0x00458150, "51", "push"),
            (0x00458151, "57", "push"),
            (0x00458152, "8b39", "mov"),
            (0x00458154, "85ff", "test"),
            (0x00458156, "7441", "je"),
            (0x00458158, "6a00", "push"),
            (0x0045815A, "8d4c2408", "lea"),
            (0x0045815E, "e84fab0d00", "call"),
            (0x00458163, "8b4704", "mov"),
            (0x00458166, "85c0", "test"),
            (0x00458168, "760b", "jbe"),
            (0x0045816A, "83f8ff", "cmp"),
            (0x0045816D, "7306", "jae"),
            (0x0045816F, "83c0ff", "add"),
            (0x00458172, "894704", "mov"),
            (0x00458175, "56", "push"),
            (0x00458176, "8b7704", "mov"),
            (0x00458179, "f7de", "neg"),
            (0x0045817B, "1bf6", "sbb"),
            (0x0045817D, "f7d6", "not"),
            (0x0045817F, "8d4c2408", "lea"),
            (0x00458183, "23f7", "and"),
            (0x00458185, "e849ab0d00", "call"),
            (0x0045818A, "85f6", "test"),
            (0x0045818C, "740a", "je"),
            (0x0045818E, "8b06", "mov"),
            (0x00458190, "8b10", "mov"),
            (0x00458192, "6a01", "push"),
            (0x00458194, "8bce", "mov"),
            (0x00458196, "ffd2", "call"),
            (0x00458198, "5e", "pop"),
            (0x00458199, "5f", "pop"),
            (0x0045819A, "59", "pop"),
            (0x0045819B, "c3", "ret"),
        ],
        "bytes": "51578b3985ff74416a008d4c2408e84fab0d008b470485c0760b83f8ff730683c0ff894704568b7704f7de1bf6f7d68d4c240823f7e849ab0d0085f6740a8b068b106a018bceffd25e5f59c3",
        "tailcall_evidence": {
            "host_va": 0x00551784,
            "site_va": 0x00551789,
            "bytes": "e9c269f0ff",
            "mnemonic": "jmp",
            "target_va": 0x00458150,
        },
    },
    # Run 48376216654: helper 0x0053EE07 returns EAX=0x00551770 at
    # 0x005382D1; the caller invokes the returned callback at 0x005382D7.
    # This thunk JMPs to 0x0045C4A0, already in the zero-TODO closure.
    0x00551770: {
        "instructions": [
            (0x00551770, "b9b059d000", "mov"),
            (0x00551775, "e926adf0ff", "jmp"),
        ],
        "bytes": "b9b059d000e926adf0ff",
        "tailcall_evidence": {
            "host_va": 0x00551770,
            "site_va": 0x00551775,
            "bytes": "e926adf0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Run 48379636914: the same CRT resolver returns another object adjustor
    # thunk, 0x00551760. Its JMP target 0x004548A0 is a separate function start
    # absent from the previous zero-TODO closure; both spans must be compiled.
    0x00551760: {
        "instructions": [
            (0x00551760, "b9a073c600", "mov"),
            (0x00551765, "e93631f0ff", "jmp"),
        ],
        "bytes": "b9a073c600e93631f0ff",
        "tailcall_evidence": {
            "host_va": 0x00551760,
            "site_va": 0x00551765,
            "bytes": "e93631f0ff",
            "mnemonic": "jmp",
            "target_va": 0x004548A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Complete 14-byte destination function reached by the thunk's JMP.
    0x004548A0: {
        "instructions": [
            (0x004548A0, "8b01", "mov"),
            (0x004548A2, "85c0", "test"),
            (0x004548A4, "7407", "je"),
            (0x004548A6, "50", "push"),
            (0x004548A7, "e808fb0d00", "call"),
            (0x004548AC, "59", "pop"),
            (0x004548AD, "c3", "ret"),
        ],
        "bytes": "8b0185c0740750e808fb0d0059c3",
    },
    # Run 48381973371: the CRT callback helper returned this adjustor thunk.
    # It moves ECX=0x009DDE20 and jumps to 0x0045C4A0, already in zero-TODO.
    0x00551750: {
        "instructions": [
            (0x00551750, "b920de9d00", "mov"),
            (0x00551755, "e946adf0ff", "jmp"),
        ],
        "bytes": "b920de9d00e946adf0ff",
        "tailcall_evidence": {
            "host_va": 0x00551750,
            "site_va": 0x00551755,
            "bytes": "e946adf0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Run 48384732634: CRT helper 0x0053EE07 returned EAX=0x00551740,
    # then caller 0x005382D7 invoked it. Its thunk jumps to a short trampoline
    # at 0x00408750, which in turn jumps to the 25-byte function 0x004083A0.
    0x00551740: {
        "instructions": [
            (0x00551740, "b998533d01", "mov"),
            (0x00551745, "e90670ebff", "jmp"),
        ],
        "bytes": "b998533d01e90670ebff",
        "tailcall_evidence": {
            "host_va": 0x00551740,
            "site_va": 0x00551745,
            "bytes": "e90670ebff",
            "mnemonic": "jmp",
            "target_va": 0x00408750,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    0x00408750: {
        "instructions": [
            (0x00408750, "e94bfcffff", "jmp"),
        ],
        "bytes": "e94bfcffff",
        "tailcall_evidence": {
            "host_va": 0x00408750,
            "site_va": 0x00408750,
            "bytes": "e94bfcffff",
            "mnemonic": "jmp",
            "target_va": 0x004083A0,
        },
    },
    0x004083A0: {
        "instructions": [
            (0x004083A0, "56", "push"),
            (0x004083A1, "57", "push"),
            (0x004083A2, "8bf9", "mov"),
            (0x004083A4, "33f6", "xor"),
            (0x004083A6, "56", "push"),
            (0x004083A7, "8bcf", "mov"),
            (0x004083A9, "e872ffffff", "call"),
            (0x004083AE, "83c601", "add"),
            (0x004083B1, "83fe02", "cmp"),
            (0x004083B4, "7cf0", "jl"),
            (0x004083B6, "5f", "pop"),
            (0x004083B7, "5e", "pop"),
            (0x004083B8, "c3", "ret"),
        ],
        "bytes": "56578bf933f6568bcfe872ffffff83c60183fe027cf05f5ec3",
    },
    # Run 48387428740: CRT helper 0x0053EE07 returned EAX=0x00551730;
    # caller 0x005382D7 invoked it through CALL EAX. This exact 10-byte
    # adjustor thunk JMPs to 0x004548A0, already a verified zero-TODO root.
    0x00551730: {
        "instructions": [
            (0x00551730, "b9d8346201", "mov"),
            (0x00551735, "e96631f0ff", "jmp"),
        ],
        "bytes": "b9d8346201e96631f0ff",
        "tailcall_evidence": {
            "host_va": 0x00551730,
            "site_va": 0x00551735,
            "bytes": "e96631f0ff",
            "mnemonic": "jmp",
            "target_va": 0x004548A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Run 48593155907: after 0x00551730 returned through 0x004548A0,
    # the CRT FLS callback path produced a second adjustor thunk at 0x00551720.
    # It moves ECX=0x009DC628 and tail-jumps to 0x0045C4A0, already in closure.
    0x00551720: {
        "instructions": [
            (0x00551720, "b928c69d00", "mov"),
            (0x00551725, "e976adf0ff", "jmp"),
        ],
        "bytes": "b928c69d00e976adf0ff",
        "tailcall_evidence": {
            "host_va": 0x00551720,
            "site_va": 0x00551725,
            "bytes": "e976adf0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Run 48596202241 on 45447d0: the same CRT callback path returned the
    # next object adjustor thunk at 0x00551710. This ten-byte entry moves
    # ECX=0x009E02F8 and JMPs to 0x0045C4A0, which is already in zero-TODO.
    0x00551710: {
        "instructions": [
            (0x00551710, "b9f8029e00", "mov"),
            (0x00551715, "e986adf0ff", "jmp"),
        ],
        "bytes": "b9f8029e00e986adf0ff",
        "tailcall_evidence": {
            "host_va": 0x00551710,
            "site_va": 0x00551715,
            "bytes": "e986adf0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Run 48618495327 on commit 206b893: CRT callback resolver returned
    # EAX=0x00551700 at 0x005382D1; CALL EAX at 0x005382D7 then faulted.
    # This two-instruction thunk moves ECX=0x008D1918 and jumps to the
    # already zero-TODO-lifted common adjustor target 0x0045C4A0.
    0x00551700: {
        "instructions": [
            (0x00551700, "b918198d00", "mov"),
            (0x00551705, "e996adf0ff", "jmp"),
        ],
        "bytes": "b918198d00e996adf0ff",
        "tailcall_evidence": {
            "host_va": 0x00551700,
            "site_va": 0x00551705,
            "bytes": "e996adf0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Run 48620926601 on commit 0f1bc68: CRT callback resolver returned
    # EAX=0x005516F0 and caller 0x005382D7 invoked it through CALL EAX.
    # This ten-byte thunk moves ECX=0x0092D800 and jumps to existing
    # zero-TODO target 0x0045C4A0.
    0x005516F0: {
        "instructions": [
            (0x005516F0, "b900d89200", "mov"),
            (0x005516F5, "e9a6adf0ff", "jmp"),
        ],
        "bytes": "b900d89200e9a6adf0ff",
        "tailcall_evidence": {
            "host_va": 0x005516F0,
            "site_va": 0x005516F5,
            "bytes": "e9a6adf0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Run 48623238569 (Full Closure #627): GetProcAddress returned EAX=0x005516E0
    # inside CRT resolver 0x0053ED90; its CALL EAX at 0x0053EDF2 faulted with
    # E0000003 because this valid ten-byte adjustor thunk was absent from closure.
    # The thunk's MOV ECX / JMP target is byte-verified against the pinned PE.
    0x005516E0: {
        "instructions": [
            (0x005516E0, "b948e0cb00", "mov"),
            (0x005516E5, "e9b6adf0ff", "jmp"),
        ],
        "bytes": "b948e0cb00e9b6adf0ff",
        "tailcall_evidence": {
            "host_va": 0x005516E0,
            "site_va": 0x005516E5,
            "bytes": "e9b6adf0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x0053ED90,
            "site_va": 0x0053EDF2,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x0053EDE4,
            "pointer_load_bytes": "ff15f8fd6300",
            "pointer_load_mnemonic": "call",
        },
    },
    # Run 48630892050: the TLS GetValue path returned this exact callback thunk.
    # PE bytes show MOV ECX=0x00C7D8C0 followed by JMP to the shared, already
    # zero-TODO adjustor helper 0x0045C4A0. The callback pointer is loaded by
    # TlsGetValue at 0x0053EDB4 and invoked at 0x0053EDB6.
    0x005516D0: {
        "instructions": [
            (0x005516D0, "b9c0d8c700", "mov"),
            (0x005516D5, "e9c6adf0ff", "jmp"),
        ],
        "bytes": "b9c0d8c700e9c6adf0ff",
        "tailcall_evidence": {
            "host_va": 0x005516D0,
            "site_va": 0x005516D5,
            "bytes": "e9c6adf0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x0053ED90,
            "site_va": 0x0053EDB6,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x0053EDB4,
            "pointer_load_bytes": "ffd6",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "esi",
        },
    },
    # Run 48680318081: the next observed TLS callback returned EAX=0x005516C0.
    # The pinned PE confirms a 10-byte MOV-ECX/JMP adjustor thunk to 0x0045C4A0;
    # TlsGetValue is called at 0x0053EDB4 and its result is invoked at 0x0053EDB6.
    0x005516C0: {
        "instructions": [
            (0x005516C0, "b9f80d5c01", "mov"),
            (0x005516C5, "e9d6adf0ff", "jmp"),
        ],
        "bytes": "b9f80d5c01e9d6adf0ff",
        "tailcall_evidence": {
            "host_va": 0x005516C0,
            "site_va": 0x005516C5,
            "bytes": "e9d6adf0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x0053ED90,
            "site_va": 0x0053EDB6,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x0053EDB4,
            "pointer_load_bytes": "ffd6",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "esi",
        },
    },
    # Run 48710857987: Xenia reached the next TLS callback thunk after 0x005516C0.
    # The original HD 1.11 PE bytes are MOV ECX,0x00AE6EE0; JMP 0x0045C4A0.
    # TlsGetValue at 0x0053EDB4 returns this pointer; CALL EAX is at 0x0053EDB6.
    0x005516B0: {
        "instructions": [
            (0x005516B0, "b9e06eae00", "mov"),
            (0x005516B5, "e9e6adf0ff", "jmp"),
        ],
        "bytes": "b9e06eae00e9e6adf0ff",
        "tailcall_evidence": {
            "host_va": 0x005516B0,
            "site_va": 0x005516B5,
            "bytes": "e9e6adf0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x0053ED90,
            "site_va": 0x0053EDB6,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x0053EDB4,
            "pointer_load_bytes": "ffd6",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "esi",
        },
    },
    # Run 48713356410: Xenia resolved the next TLS callback after 0x005516B0.
    # The exact HD 1.11 PE bytes are MOV ECX,0x00A1A938; JMP 0x0045C4A0.
    # Xenia trace: CRT callback resolver 0x0053EE07 returned EAX=0x005516A0;
    # caller 0x00538259 invoked it through CALL EAX at 0x005382D7.
    # Original PE32 thunk MOVs ECX=0x00A1A938 and tail-jumps to 0x0045C4A0.
    0x005516A0: {
        "instructions": [
            (0x005516A0, "b938a9a100", "mov"),
            (0x005516A5, "e9f6adf0ff", "jmp"),
        ],
        "bytes": "b938a9a100e9f6adf0ff",
        "tailcall_evidence": {
            "host_va": 0x005516A0,
            "site_va": 0x005516A5,
            "bytes": "e9f6adf0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07"
        },
    },
    # Run 48718855544: Xenia passed 0x005516A0 and resolved the next TLS callback.
    # Exact original HD 1.11 PE bytes: MOV ECX,0x00889BF0; JMP 0x0045C4A0.
    # Xenia trace: CRT callback resolver 0x0053EE07 returned EAX=0x00551690;
    # caller 0x00538259 invoked it through CALL EAX at 0x005382D7.
    # Original PE32 thunk MOVs ECX=0x00889BF0 and tail-jumps to 0x0045C4A0.
    0x00551690: {
        "instructions": [
            (0x00551690, "b9f09b8800", "mov"),
            (0x00551695, "e906aef0ff", "jmp"),
        ],
        "bytes": "b9f09b8800e906aef0ff",
        "tailcall_evidence": {
            "host_va": 0x00551690,
            "site_va": 0x00551695,
            "bytes": "e906aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07"
        },
    },
    # Run 48720258810: Xenia executed 0x00551690, then resolved this next TLS callback.
    # Exact HD 1.11 PE bytes: MOV ECX,0x00E0CF90; JMP 0x0045C4A0.
    # Xenia trace: CRT callback resolver 0x0053EE07 returned EAX=0x00551680;
    # caller 0x00538259 invoked it through CALL EAX at 0x005382D7.
    # Original PE32 thunk MOVs ECX=0x00E0CF90 and tail-jumps to 0x0045C4A0.
    0x00551680: {
        "instructions": [
            (0x00551680, "b990cfe000", "mov"),
            (0x00551685, "e916aef0ff", "jmp"),
        ],
        "bytes": "b990cfe000e916aef0ff",
        "tailcall_evidence": {
            "host_va": 0x00551680,
            "site_va": 0x00551685,
            "bytes": "e916aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07"
        },
    },
    # Run 48721491294: Xenia executed 0x00551680 and resolved the next TLS callback.
    # Exact HD 1.11 PE bytes: MOV ECX,0x01623060; JMP 0x0045C4A0.
    # Xenia trace: CRT callback resolver 0x0053EE07 returned EAX=0x00551670;
    # caller 0x00538259 invoked it through CALL EAX at 0x005382D7.
    # Original PE32 thunk MOVs ECX=0x01623060 and tail-jumps to 0x0045C4A0.
    0x00551670: {
        "instructions": [
            (0x00551670, "b960306201", "mov"),
            (0x00551675, "e926aef0ff", "jmp"),
        ],
        "bytes": "b960306201e926aef0ff",
        "tailcall_evidence": {
            "host_va": 0x00551670,
            "site_va": 0x00551675,
            "bytes": "e926aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07"
        },
    },
    # Xenia run 48724509888: CRT callback resolver 0x0053EE07 returned
    # EAX=0x00551660; caller 0x00538259 invoked it with CALL EAX at 0x005382D7.
    # Original HD 1.11 bytes: MOV ECX,0x0129CF18; JMP 0x0045C4A0.
    # CFG catalog confirms an independent 10-byte function start with no incoming direct branches.
    0x00551660: {
        "instructions": [
            (0x00551660, "b918cf2901", "mov"),
            (0x00551665, "e936aef0ff", "jmp"),
        ],
        "bytes": "b918cf2901e936aef0ff",
        "tailcall_evidence": {
            "host_va": 0x00551660,
            "site_va": 0x00551665,
            "bytes": "e936aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07"
        },
    },
    # Xenia full-closure run 48794601635: CRT callback resolver 0x0053EE07
    # returned EAX=0x00551650; caller 0x00538259 invoked it through CALL EAX
    # at 0x005382D7. Original HD 1.11 PE32 bytes are MOV ECX,0x00DAB3D8;
    # JMP 0x0045C4A0. The independent CFG gate must confirm entry_kind=start.
    0x00551650: {
        "instructions": [
            (0x00551650, "b9d8b3da00", "mov"),
            (0x00551655, "e946aef0ff", "jmp"),
        ],
        "bytes": "b9d8b3da00e946aef0ff",
        "tailcall_evidence": {
            "host_va": 0x00551650,
            "site_va": 0x00551655,
            "bytes": "e946aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },

    # Xenia full-closure run 48846035238: the first guest dispatch from the
    # startup seed 0x005394D4 selected 0x00551640 (dispatch step 1). The exact
    # HD 1.11 PE32 CFG row is an independent 10-byte start with no direct
    # incoming branches: MOV ECX,0x0141F6D0; JMP 0x0045C4A0.
    0x00551640: {
        "instructions": [
            (0x00551640, "b9d0f64101", "mov"),
            (0x00551645, "e956aef0ff", "jmp"),
        ],
        "bytes": "b9d0f64101e956aef0ff",
        "tailcall_evidence": {
            "host_va": 0x00551640,
            "site_va": 0x00551645,
            "bytes": "e956aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "runtime_dispatch_evidence": {
            "host_va": 0x005394D4,
            "pre_dispatch_eip": 0x005394D4,
            "post_dispatch_eip": 0x00551640,
            "observed_target": 0x00551640,
            "dispatch_step": 1,
        },
    },

    # Xenia full-closure run 48848158133: after the resolver returned
    # 0x00551640, the next call through the same CRT callback path returned
    # 0x00551630. The original HD 1.11 PE32 CFG row is a separate 10-byte
    # function start with no incoming direct branches.
    0x00551630: {
        "instructions": [
            (0x00551630, "b9b80c8d00", "mov"),
            (0x00551635, "e966aef0ff", "jmp"),
        ],
        "bytes": "b9b80c8d00e966aef0ff",
        "tailcall_evidence": {
            "host_va": 0x00551630,
            "site_va": 0x00551635,
            "bytes": "e966aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },

    # Xenia full-closure run 48849944281: after the resolver returned
    # 0x00551620, the original caller invoked it with CALL EAX at 0x005382D7.
    # Exact HD 1.11 PE32 CFG evidence: a standalone 10-byte start, no direct
    # incoming branches; it sets ECX=0x008D150C then JMPs to 0x004548A0.
    0x00551620: {
        "instructions": [
            (0x00551620, "b90c158d00", "mov"),
            (0x00551625, "e97632f0ff", "jmp"),
        ],
        "bytes": "b90c158d00e97632f0ff",
        "tailcall_evidence": {
            "host_va": 0x00551620,
            "site_va": 0x00551625,
            "bytes": "e97632f0ff",
            "mnemonic": "jmp",
            "target_va": 0x004548A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Xenia full-closure run 48852035623: TLS/FLS callback resolver
    # 0x0053EE07 loads the per-thread function pointer at PTD+0x1FC.
    # The original PE invokes the returned EAX with CALL EAX at 0x0053EE2D;
    # the pointer load is CALL ESI at 0x0053EE2B. Exact PE32 bytes were
    # checked in the original HD 1.11 disassembly and CFG: independent start,
    # 10 bytes, no incoming direct branches.
    0x00551610: {
        "instructions": [
            (0x00551610, "b9189d8c00", "mov"),
            (0x00551615, "e986c8eeff", "jmp"),
        ],
        "bytes": "b9189d8c00e986c8eeff",
        "tailcall_evidence": {
            "host_va": 0x00551610,
            "site_va": 0x00551615,
            "bytes": "e986c8eeff",
            "mnemonic": "jmp",
            "target_va": 0x0043DEA0,
        },
        "indirect_call_evidence": {
            "host_va": 0x0053EE07,
            "site_va": 0x0053EE2D,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x0053EE2B,
            "pointer_load_bytes": "ffd6",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "esi",
        },
    },
    # Xenia full-closure run 48854156385: observed the exact JMP from
    # 0x00551610 land at this independent 15-byte CFG function start.
    # The catalog shows no other incoming direct branch. Keep this explicit
    # because the direct-call lifter does not follow unconditional JMP edges.
    0x0043DEA0: {
        "instructions": [
            (0x0043DEA0, "8b4108", "mov"),
            (0x0043DEA3, "85c0", "test"),
            (0x0043DEA5, "7407", "je"),
            (0x0043DEA7, "50", "push"),
            (0x0043DEA8, "e807650f00", "call"),
            (0x0043DEAD, "59", "pop"),
            (0x0043DEAE, "c3", "ret"),
        ],
        "bytes": "8b410885c0740750e807650f0059c3",
    },
    # Run 48856356098: CRT callback resolver returned 0x00551600; the
    # caller invokes EAX at 0x005382D7 after querying 0x0053EE07.
    # This standalone 10-byte adjustor thunk sets ECX=0x0129E1C0 and jumps
    # to the independently recovered 78-byte cleanup function below.
    0x00551600: {
        "instructions": [
            (0x00551600, "b9c0e12901", "mov"),
            (0x00551605, "e9b6e5eeff", "jmp"),
        ],
        "bytes": "b9c0e12901e9b6e5eeff",
        "tailcall_evidence": {
            "host_va": 0x00551600,
            "site_va": 0x00551605,
            "bytes": "e9b6e5eeff",
            "mnemonic": "jmp",
            "target_va": 0x0043FBC0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Exact HD 1.11 cleanup function reached by the unconditional JMP at
    # 0x00551605. It releases four object-owned pointers and returns.
    0x0043FBC0: {
        "instructions": [
            (0x0043FBC0, "56", "push"),
            (0x0043FBC1, "8bf1", "mov"),
            (0x0043FBC3, "8b4678", "mov"),
            (0x0043FBC6, "85c0", "test"),
            (0x0043FBC8, "7409", "je"),
            (0x0043FBCA, "50", "push"),
            (0x0043FBCB, "e8e4470f00", "call"),
            (0x0043FBD0, "83c404", "add"),
            (0x0043FBD3, "8b8680000000", "mov"),
            (0x0043FBD9, "85c0", "test"),
            (0x0043FBDB, "7409", "je"),
            (0x0043FBDD, "50", "push"),
            (0x0043FBDE, "e8d1470f00", "call"),
            (0x0043FBE3, "83c404", "add"),
            (0x0043FBE6, "8b8688000000", "mov"),
            (0x0043FBEC, "85c0", "test"),
            (0x0043FBEE, "7409", "je"),
            (0x0043FBF0, "50", "push"),
            (0x0043FBF1, "e8be470f00", "call"),
            (0x0043FBF6, "83c404", "add"),
            (0x0043FBF9, "8bb690000000", "mov"),
            (0x0043FBFF, "85f6", "test"),
            (0x0043FC01, "7409", "je"),
            (0x0043FC03, "56", "push"),
            (0x0043FC04, "e8ab470f00", "call"),
            (0x0043FC09, "83c404", "add"),
            (0x0043FC0C, "5e", "pop"),
            (0x0043FC0D, "c3", "ret"),
        ],
        "bytes": "568bf18b467885c0740950e8e4470f0083c4048b868000000085c0740950e8d1470f0083c4048b868800000085c0740950e8be470f0083c4048bb69000000085f6740956e8ab470f0083c4045ec3",
    },
    # Run 48858426267: Xenia's CRT/FLS resolver returned 0x005515F0 and
    # the caller attempted it at 0x005382D7; the 36th root was still missing.
    # Exact HD 1.11 PE32 body: MOV ECX,0x0092D7EC; JMP 0x0045C4A0.
    # The CFG catalog confirms an independent 10-byte function start.
    0x005515F0: {
        "instructions": [
            (0x005515F0, "b9ecd79200", "mov"),
            (0x005515F5, "e9a6aef0ff", "jmp"),
        ],
        "bytes": "b9ecd79200e9a6aef0ff",
        "tailcall_evidence": {
            "host_va": 0x005515F0,
            "site_va": 0x005515F5,
            "bytes": "e9a6aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Full Closure run #927: after lifting 0x005515F0, Xenia's exact CRT/FLS
    # callback resolver reached 0x005515E0 through the same guest callback
    # enumeration call site. The original PE32/CFG catalog shows one
    # independent 10-byte start, two blocks, three instructions and zero
    # incoming direct branches. Exact body: MOV ECX,0x008D0CF8; JMP 0x0045C4A0.
    0x005515E0: {
        "instructions": [
            (0x005515E0, "b9f80c8d00", "mov"),
            (0x005515E5, "e9b6ae f0ff".replace(" ", ""), "jmp"),
        ],
        "bytes": "b9f80c8d00e9b6aef0ff",
        "tailcall_evidence": {
            "host_va": 0x005515E0,
            "site_va": 0x005515E5,
            "bytes": "e9b6aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Full Closure run #928: after dispatching the existing 0x005515E0
    # callback, the same CRT/FLS resolver returned 0x005515D0 as the next
    # callback target. The PE32 catalog confirms an independent 10-byte start,
    # two CFG blocks, three catalog instructions and zero incoming direct
    # branches. Exact body: MOV ECX,0x009E029C; JMP 0x0045C4A0.
    0x005515D0: {
        "instructions": [
            (0x005515D0, "b99c029e00", "mov"),
            (0x005515D5, "e9c6aef0ff", "jmp"),
        ],
        "bytes": "b99c029e00e9c6aef0ff",
        "tailcall_evidence": {
            "host_va": 0x005515D0,
            "site_va": 0x005515D5,
            "bytes": "e9c6aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
    },
    # Full Closure run #931: after the resolver helper at 0x0053EE07
    # returned EAX=0x005515C0, the runtime callback path attempted that exact
    # target through the established 0x005382D7 indirect CALL EAX site.
    # PE32 CFG: independent start, 10 bytes, 2 blocks, 3 instructions,
    # zero incoming direct branches, not yet in zero-TODO closure.
    # Exact body: MOV ECX,0x00C66268; JMP 0x0045C4A0.
    0x005515C0: {
        "instructions": [
            (0x005515C0, "b96862c600", "mov"),
            (0x005515C5, "e9d6aef0ff", "jmp"),
        ],
        "bytes": "b96862c600e9d6aef0ff",
        "tailcall_evidence": {
            "host_va": 0x005515C0,
            "site_va": 0x005515C5,
            "bytes": "e9d6aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
        "dynamic_trace_evidence": {
            "resolver_guest_va": 0x0053EE07,
            "resolver_trace_ordinal": 283814,
            "resolver_eip_after": 0x005382D6,
            "resolver_eax_after": 0x005515C0,
            "dispatch_guest_va": 0x01808080,
            "dispatch_eip_after": 0x005515C0,
            "dispatch_exception": 0xE0000003,
        },
    },
    # Full Closure run #935: CRT resolver 0x0053EE07 returned EAX=0x005515B0
    # at trace ordinal 283827; dispatcher then attempted this exact target.
    # PE32 CFG: independent start, 10 bytes, 2 blocks, 3 instructions,
    # zero incoming direct branches, outside the prior zero-TODO closure.
    # Body: MOV ECX,0x00889BD4; JMP 0x0045C4A0.
    0x005515B0: {
        "instructions": [
            (0x005515B0, "b9d49b8800", "mov"),
            (0x005515B5, "e9e6aef0ff", "jmp"),
        ],
        "bytes": "b9d49b8800e9e6aef0ff",
        "tailcall_evidence": {
            "host_va": 0x005515B0,
            "site_va": 0x005515B5,
            "bytes": "e9e6aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
        "dynamic_trace_evidence": {
            "resolver_guest_va": 0x0053EE07,
            "resolver_trace_ordinal": 283827,
            "resolver_eip_after": 0x005382D6,
            "resolver_eax_after": 0x005515B0,
            "dispatch_guest_va": 0x01808080,
            "dispatch_eip_after": 0x005515B0,
            "dispatch_exception": 0xE0000003,
        },
    },
    # Full Closure #942: callback chain advanced beyond 0x005515A0 and faulted
    # at this independently catalogued PE32 function start.
    # CFG: 10 bytes, 2 blocks, 3 instructions, zero incoming direct branches.
    # Body: MOV ECX,0x00A0FB80; JMP 0x0045C4A0.
    0x00551590: {
        "instructions": [
            (0x00551590, "b980fba000", "mov"),
            (0x00551595, "e906aff0ff", "jmp"),
        ],
        "bytes": "b980fba000e906aff0ff",
        "tailcall_evidence": {
            "host_va": 0x00551590,
            "site_va": 0x00551595,
            "bytes": "e906aff0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
        "dynamic_trace_evidence": {
            "resolver_guest_va": 0x0053EE07,
            "resolver_trace_ordinal": 283853,
            "resolver_eip_after": 0x005382D6,
            "dispatch_guest_va": 0x01808080,
            "dispatch_trace_ordinal": 283857,
            "dispatch_eip_after": 0x00551590,
            "dispatch_exception": 0xE0000003,
        },
    },
    # Full Closure run #939: resolver 0x0053EE07 returned EAX=0x005515A0
    # (trace ordinal 283840); dispatcher faulted at this exact callback.
    # PE32 CFG: independent start, 10 bytes, 2 blocks, 3 instructions,
    # zero incoming direct branches, outside previous zero-TODO closure.
    # Body: MOV ECX,0x00A0F700; JMP 0x0045C4A0.
    0x005515A0: {
        "instructions": [
            (0x005515A0, "b900f7a000", "mov"),
            (0x005515A5, "e9f6aef0ff", "jmp"),
        ],
        "bytes": "b900f7a000e9f6aef0ff",
        "tailcall_evidence": {
            "host_va": 0x005515A0,
            "site_va": 0x005515A5,
            "bytes": "e9f6aef0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "indirect_call_evidence": {
            "host_va": 0x00538259,
            "site_va": 0x005382D7,
            "bytes": "ffd0",
            "mnemonic": "call",
            "operand": "eax",
            "pointer_load_site_va": 0x005382D1,
            "pointer_load_bytes": "e8316b0000",
            "pointer_load_mnemonic": "call",
            "pointer_load_operand": "0x53ee07",
        },
        "dynamic_trace_evidence": {
            "resolver_guest_va": 0x0053EE07,
            "resolver_trace_ordinal": 283840,
            "resolver_eip_after": 0x005382D6,
            "resolver_eax_after": 0x005515A0,
            "dispatch_guest_va": 0x01808080,
            "dispatch_eip_after": 0x005515A0,
            "dispatch_exception": 0xE0000003,
        },
    },


    # Full Closure run 48981132227: CRT callback-table dispatch returned this
    # exact PE32 adjustor thunk. CFG: independent start, 10-byte span, 2 blocks,
    # zero incoming branches. The callback was reached from 0x0053EE07 and
    # 0x0053EDFE (trace ordinals 283840 and 283847).
    # Body: MOV ECX,0x0129CF90; JMP 0x0045B560.
    0x00551580: {
        "instructions": [
            (0x00551580, "b990cf2901", "mov"),
            (0x00551585, "e9d69ff0ff", "jmp"),
        ],
        "bytes": "b990cf2901e9d69ff0ff",
        "tailcall_evidence": {
            "host_va": 0x00551580,
            "site_va": 0x00551585,
            "bytes": "e9d69ff0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045B560,
        },
        "dynamic_trace_evidence": {
            "resolver_guest_va": 0x0053EE07,
            "resolver_trace_ordinal": 283840,
            "resolver_eip_after": 0x00551580,
            "resolver_eax_after": 0x00551580,
            "dispatch_guest_va": 0x0053EDFE,
            "dispatch_trace_ordinal": 283847,
            "dispatch_eip_after": 0x00551580,
            "dispatch_exception": 0xE0000003,
        },
    },

    # Full Closure run 48986900484: the CRT resolver returned this exact
    # callback at trace ordinal 283840; the TLS callback dispatcher invoked it
    # at ordinal 283847 and faulted closed at this independent 10-byte CFG start.
    # PE32 bytes: MOV ECX,0x00C66278; JMP 0x0045C4A0.
    0x00551570: {
        "instructions": [
            (0x00551570, "b97862c600", "mov"),
            (0x00551575, "e926aff0ff", "jmp"),
        ],
        "bytes": "b97862c600e926aff0ff",
        "tailcall_evidence": {
            "host_va": 0x00551570,
            "site_va": 0x00551575,
            "bytes": "e926aff0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045C4A0,
        },
        "dynamic_trace_evidence": {
            "resolver_guest_va": 0x0053EE07,
            "resolver_trace_ordinal": 283840,
            "resolver_eip_after": 0x00551570,
            "resolver_eax_after": 0x00551570,
            "dispatch_guest_va": 0x0053EDFE,
            "dispatch_trace_ordinal": 283847,
            "dispatch_eip_after": 0x00551570,
            "dispatch_exception": 0xE0000003,
        },
    },

    # Full Closure run 48984144669: the 0x00551580 adjustor thunk tail-jumped
    # here and Xenia faulted at this exact independent PE32 function start.
    # CFG: 8-byte span, 1 block, 2 instructions; two incoming branch sources.
    # Leaf body: MOV dword ptr [ECX+8],2; RET.
    0x0045B560: {
        "instructions": [
            (0x0045B560, "c7410802000000", "mov"),
            (0x0045B567, "c3", "ret"),
        ],
        "bytes": "c7410802000000c3",
        "tailcall_evidence": {
            "host_va": 0x00551580,
            "site_va": 0x00551585,
            "bytes": "e9d69ff0ff",
            "mnemonic": "jmp",
            "target_va": 0x0045B560,
        },
        "dynamic_trace_evidence": {
            "source_root_va": 0x00551580,
            "source_tailcall_site_va": 0x00551585,
            "source_tailcall_target_va": 0x0045B560,
            "dispatch_guest_va": 0x00551580,
            "dispatch_trace_ordinal": 283871,
            "dispatch_eip_after": 0x0045B560,
            "dispatch_exception": 0xE0000003,
        },
    },
}
if tuple(runtime_dispatch_root_specs) != runtime_dispatch_seeds:
    raise SystemExit("RUNTIME_DISPATCH_SEED_FAIL: observed-root set/order mismatch")
for runtime_dispatch_root_va, expected in runtime_dispatch_root_specs.items():
    runtime_dispatch_root = by_va.get(runtime_dispatch_root_va)
    expected_runtime_dispatch_size = len(bytes.fromhex(expected["bytes"]))
    expected_runtime_dispatch_instruction_count = len(expected["instructions"])
    runtime_dispatch_entry_end = runtime_dispatch_root_va + expected_runtime_dispatch_size
    runtime_dispatch_instructions = sorted(
        (ins for block in (runtime_dispatch_root or {}).get("blocks", [])
         for ins in block.get("instructions", [])
         if runtime_dispatch_root_va <= int(ins["address"]) < runtime_dispatch_entry_end),
        key=lambda ins: int(ins["address"]),
    )
    if (runtime_dispatch_root is None or
            runtime_dispatch_root.get("entry_kind") != "start" or
            int(runtime_dispatch_root.get("size", 0)) != expected_runtime_dispatch_size or
            len(runtime_dispatch_instructions) != expected_runtime_dispatch_instruction_count):
        raise SystemExit(
            f"RUNTIME_DISPATCH_SEED_FAIL: 0x{runtime_dispatch_root_va:08X} "
            f"is not the recovered {expected_runtime_dispatch_size}-byte/"
            f"{expected_runtime_dispatch_instruction_count}-instruction entry span"
        )
    actual_runtime_dispatch_instructions = [
        (int(ins["address"]), ins.get("bytes", "").lower(),
         ins.get("mnemonic", "").lower())
        for ins in runtime_dispatch_instructions
    ]
    expected_runtime_dispatch_bytes = bytes.fromhex(expected["bytes"])
    runtime_dispatch_bytes = init_pe.get_data(
        runtime_dispatch_root_va - init_image_base,
        len(expected_runtime_dispatch_bytes),
    )
    if (actual_runtime_dispatch_instructions != expected["instructions"] or
            runtime_dispatch_bytes != expected_runtime_dispatch_bytes):
        raise SystemExit(
            f"RUNTIME_DISPATCH_SEED_FAIL: PE bytes/instructions mismatch "
            f"at 0x{runtime_dispatch_root_va:08X}"
        )
    runtime_dispatch_trace = expected.get("runtime_dispatch_evidence")
    if runtime_dispatch_trace:
        runtime_dispatch_host_va = int(runtime_dispatch_trace["host_va"])
        runtime_dispatch_host = by_va.get(runtime_dispatch_host_va)
        if (runtime_dispatch_host_va not in startup_seeds or
                runtime_dispatch_host is None or
                runtime_dispatch_host.get("entry_kind") != "start" or
                int(runtime_dispatch_trace["pre_dispatch_eip"]) != runtime_dispatch_host_va or
                int(runtime_dispatch_trace["post_dispatch_eip"]) != runtime_dispatch_root_va or
                int(runtime_dispatch_trace["observed_target"]) != runtime_dispatch_root_va or
                int(runtime_dispatch_trace["dispatch_step"]) != 1):
            raise SystemExit(
                f"RUNTIME_DISPATCH_SEED_FAIL: startup dispatch provenance mismatch "
                f"at 0x{runtime_dispatch_root_va:08X}"
            )
        print(
            f"RUNTIME_DISPATCH_STARTUP_TRACE_AUDIT_PASS "
            f"host=0x{runtime_dispatch_host_va:08X} "
            f"target=0x{runtime_dispatch_root_va:08X} step=1"
        )
    tailcall = expected.get("tailcall_evidence")
    if tailcall:
        host_va = int(tailcall["host_va"])
        site_va = int(tailcall["site_va"])
        branch_bytes = bytes.fromhex(tailcall["bytes"])
        host_row = by_va.get(host_va)
        host_instruction = {
            int(ins["address"]): ins
            for block in (host_row or {}).get("blocks", [])
            for ins in block.get("instructions", [])
        }.get(site_va)
        pe_branch_bytes = init_pe.get_data(site_va - init_image_base, len(branch_bytes))
        try:
            catalog_target = int(str(host_instruction.get("op_str", "")).strip(), 0)
        except (AttributeError, TypeError, ValueError):
            raise SystemExit(
                f"RUNTIME_DISPATCH_SEED_FAIL: tail-call operand is not a direct target at 0x{site_va:08X}"
            )
        branch_target = (
            site_va + len(branch_bytes) +
            int.from_bytes(branch_bytes[1:], "little", signed=True)
        )
        if (host_row is None or host_row.get("entry_kind") != "start" or
                host_instruction is None or pe_branch_bytes != branch_bytes or
                host_instruction.get("bytes", "").lower() != tailcall["bytes"] or
                host_instruction.get("mnemonic", "").lower() != tailcall["mnemonic"] or
                catalog_target != int(tailcall["target_va"]) or
                branch_target != int(tailcall["target_va"])):
            raise SystemExit(
                f"RUNTIME_DISPATCH_SEED_FAIL: tail-call provenance mismatch at 0x{site_va:08X}"
            )
        print(
            f"RUNTIME_DISPATCH_TAILCALL_PE_AUDIT_PASS "
            f"caller=0x{host_va:08X} site=0x{site_va:08X} "
            f"target=0x{branch_target:08X}"
        )
    indirect_call = expected.get("indirect_call_evidence")
    if indirect_call:
        callback_host_va = int(indirect_call["host_va"])
        callback_site_va = int(indirect_call["site_va"])
        pointer_load_site_va = int(indirect_call["pointer_load_site_va"])
        callback_host = by_va.get(callback_host_va)
        callback_instructions = {
            int(ins["address"]): ins
            for block in (callback_host or {}).get("blocks", [])
            for ins in block.get("instructions", [])
        }
        callback_call = callback_instructions.get(callback_site_va)
        pointer_load = callback_instructions.get(pointer_load_site_va)
        callback_call_bytes = bytes.fromhex(indirect_call["bytes"])
        pointer_load_bytes = bytes.fromhex(indirect_call["pointer_load_bytes"])
        if (callback_host is None or callback_host.get("entry_kind") != "start" or
                callback_call is None or pointer_load is None or
                init_pe.get_data(callback_site_va - init_image_base, len(callback_call_bytes)) != callback_call_bytes or
                init_pe.get_data(pointer_load_site_va - init_image_base, len(pointer_load_bytes)) != pointer_load_bytes or
                callback_call.get("bytes", "").lower() != indirect_call["bytes"] or
                callback_call.get("mnemonic", "").lower() != indirect_call["mnemonic"] or
                callback_call.get("op_str", "").strip() != indirect_call["operand"] or
                pointer_load.get("bytes", "").lower() != indirect_call["pointer_load_bytes"] or
                pointer_load.get("mnemonic", "").lower() != indirect_call["pointer_load_mnemonic"] or
                (indirect_call.get("pointer_load_operand") is not None and
                 pointer_load.get("op_str", "").strip() != indirect_call["pointer_load_operand"])):
            raise SystemExit(
                f"RUNTIME_DISPATCH_SEED_FAIL: indirect callback provenance mismatch at 0x{callback_site_va:08X}"
            )
        print(
            f"RUNTIME_DISPATCH_INDIRECT_CALLBACK_PE_AUDIT_PASS "
            f"resolver=0x{callback_host_va:08X} source=0x{pointer_load_site_va:08X} "
            f"call=0x{callback_site_va:08X} target=0x{runtime_dispatch_root_va:08X}"
        )
    print(
        f"RUNTIME_DISPATCH_SEED_PE_AUDIT_PASS "
        f"target=0x{runtime_dispatch_root_va:08X} "
        f"bytes={len(expected_runtime_dispatch_bytes)} "
        f"instructions={len(expected['instructions'])}"
    )

init_table_bytes = init_pe.get_data(
    crt_init_table_va - init_image_base,
    len(crt_init_table_values) * 4,
)
if len(init_table_bytes) != len(crt_init_table_values) * 4:
    raise SystemExit("CRT_SEED_FAIL: truncated .CRT$XIA table in PE")
actual_init_table_values = tuple(
    int.from_bytes(init_table_bytes[offset:offset + 4], "little")
    for offset in range(0, len(init_table_bytes), 4)
)
if actual_init_table_values != crt_init_table_values:
    raise SystemExit(
        f"CRT_SEED_FAIL: .CRT$XIA PE table mismatch {actual_init_table_values!r}"
    )

crt_row = by_va.get(0x0053EE75)
if crt_row is None or crt_row.get("entry_kind") != "start" or int(crt_row.get("size", 0)) != 9:
    raise SystemExit("CRT_SEED_FAIL: fallback thunk is not a recovered 9-byte function start")
crt_instructions = sorted(
    (ins for block in crt_row.get("blocks", []) for ins in block.get("instructions", [])),
    key=lambda ins: int(ins["address"]),
)
expected_crt_instructions = [
    (0x0053EE75, "ff15f0205500", "call"),
    (0x0053EE7B, "c20400", "ret"),
]
actual_crt_instructions = [
    (int(ins["address"]), ins.get("bytes", "").lower(), ins.get("mnemonic"))
    for ins in crt_instructions
]
if actual_crt_instructions != expected_crt_instructions:
    raise SystemExit(f"CRT_SEED_FAIL: fallback thunk bytes/instructions mismatch {actual_crt_instructions!r}")

if len(crt_cleanup_rows) != 1:
    raise SystemExit("CRT_SEED_FAIL: expected exactly one critical-section cleanup funclet")
cleanup_seed = crt_cleanup_rows[0]
cleanup_va = int(cleanup_seed["va"], 16)
cleanup_row = by_va.get(cleanup_va)
if (cleanup_row is None or cleanup_row.get("entry_kind") != "start" or
        int(cleanup_row.get("size", 0)) != 9 or
        int(cleanup_row.get("num_instructions", 0)) != 4):
    raise SystemExit("CRT_SEED_FAIL: cleanup funclet is not a recovered 9-byte/4-instruction start")
cleanup_instructions = sorted(
    (ins for block in cleanup_row.get("blocks", []) for ins in block.get("instructions", [])),
    key=lambda ins: int(ins["address"]),
)
expected_cleanup_instructions = [
    (0x00542897, "6a0b", "push"),
    (0x00542899, "e82bceffff", "call"),
    (0x0054289E, "59", "pop"),
    (0x0054289F, "c3", "ret"),
]
actual_cleanup_instructions = [
    (int(ins["address"]), ins.get("bytes", "").lower(), ins.get("mnemonic"))
    for ins in cleanup_instructions
]
cleanup_bytes = bytes.fromhex(cleanup_seed.get("bytes", ""))
pe_cleanup_bytes = init_pe.get_data(cleanup_va - init_image_base, 9)
if (actual_cleanup_instructions != expected_cleanup_instructions or
        cleanup_bytes != bytes.fromhex("6a0be82bceffff59c3") or
        pe_cleanup_bytes != cleanup_bytes):
    raise SystemExit("CRT_SEED_FAIL: cleanup funclet bytes/instructions mismatch")

for seed in crt_init_rows:
    seed_va = int(seed["va"], 16)
    seed_row = by_va.get(seed_va)
    if (seed_row is None or seed_row.get("entry_kind") != "start" or
            int(seed_row.get("size", 0)) != int(seed.get("size_bytes", 0)) or
            int(seed_row.get("num_instructions", 0)) != int(seed.get("instruction_count", 0))):
        raise SystemExit(f"CRT_SEED_FAIL: invalid initializer catalog row {seed['va']}")
    seed_instructions = sorted(
        (ins for block in seed_row.get("blocks", []) for ins in block.get("instructions", [])),
        key=lambda ins: int(ins["address"]),
    )
    prefix_bytes = bytes.fromhex(seed.get("prefix_bytes", ""))
    catalog_prefix = bytes.fromhex("".join(
        ins.get("bytes", "") for ins in seed_instructions
    ))[:len(prefix_bytes)]
    pe_prefix = init_pe.get_data(seed_va - init_image_base, len(prefix_bytes))
    if catalog_prefix != prefix_bytes or pe_prefix != prefix_bytes:
        raise SystemExit(f"CRT_SEED_FAIL: initializer byte prefix mismatch {seed['va']}")
for alias_seed in shared_epilog_rows:
    alias_va = int(alias_seed["va"], 16)
    alias_size = int(alias_seed["size_bytes"])
    alias_count = int(alias_seed["instruction_count"])
    alias_row = by_va.get(alias_va)
    if (alias_seed.get("entry_kind") != "alias" or alias_row is None or
            alias_row.get("entry_kind") != "alias" or
            int(alias_row.get("size", 0)) != alias_size or
            int(alias_row.get("num_instructions", 0)) != alias_count):
        raise SystemExit(f"SHARED_EPILOG_ALIAS_FAIL: invalid alias catalog row {alias_seed['va']}")
    alias_instructions = sorted(
        (ins for block in alias_row.get("blocks", [])
         for ins in block.get("instructions", [])
         if alias_va <= int(ins["address"]) < alias_va + alias_size),
        key=lambda ins: int(ins["address"]),
    )
    cursor = alias_va
    for ins in alias_instructions:
        if int(ins["address"]) != cursor:
            raise SystemExit(f"SHARED_EPILOG_ALIAS_FAIL: instruction gap at {alias_seed['va']}")
        cursor += len(bytes.fromhex(ins.get("bytes", "")))
    expected_alias_bytes = bytes.fromhex(alias_seed.get("bytes", ""))
    catalog_alias_bytes = bytes.fromhex("".join(ins.get("bytes", "") for ins in alias_instructions))
    pe_alias_bytes = init_pe.get_data(alias_va - init_image_base, alias_size)
    if (len(alias_instructions) != alias_count or cursor != alias_va + alias_size or
            len(expected_alias_bytes) != alias_size or
            catalog_alias_bytes != expected_alias_bytes or
            pe_alias_bytes != expected_alias_bytes):
        raise SystemExit(f"SHARED_EPILOG_ALIAS_FAIL: PE/catalog byte mismatch {alias_seed['va']}")
print(f"SHARED_EPILOG_ALIAS_PE_CATALOG_PASS count={len(shared_epilog_rows)}")

static_indirect_report = json.loads(
    Path("build/closure/static-indirect-resolution.json").read_text(encoding="utf-8")
)
static_indirect_targets = tuple(
    int(value, 16) for value in static_indirect_report.get("resolved_targets", [])
)
parallel_dispatch_report = json.loads(
    Path("build/closure/parallel-dispatch-root-audit.json").read_text(encoding="utf-8")
)
if parallel_dispatch_report.get("source", {}).get("pe32_sha256") != "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0":
    raise SystemExit("PARALLEL_DISPATCH_FAIL: source PE hash mismatch")
if parallel_dispatch_report.get("dispatch", {}).get("catalog_start_validation") != "PASS":
    raise SystemExit("PARALLEL_DISPATCH_FAIL: catalog start validation absent")
if parallel_dispatch_report.get("dispatch", {}).get("table_slots") != 70:
    raise SystemExit("PARALLEL_DISPATCH_FAIL: expected exactly 70 pointer slots")
if parallel_dispatch_report.get("dispatch", {}).get("unique_callable_targets") != 67:
    raise SystemExit("PARALLEL_DISPATCH_FAIL: expected 67 unique callable targets")
parallel_dispatch_targets = tuple(
    int(value, 16) for value in parallel_dispatch_report["dispatch"]["targets"]
)
seeds = (startup_seeds + seh_handler_seeds + runtime_dispatch_seeds +
         eh3_funclet_seeds + crt_seed_vas + crt_cpp_init_vas +
         shared_epilog_vas + shared_block_vas +
         static_indirect_targets + parallel_dispatch_targets)
seeds = tuple(dict.fromkeys(seeds))
missing = [va for va in seeds if va not in by_va]
if missing:
    raise SystemExit("CLOSURE_FAIL: missing start/alias seed rows " + repr([hex(x) for x in missing]))
seed_entry_kinds = {
    f"0x{va:08X}": by_va[va].get("entry_kind", "unknown")
    for va in seeds
}
runtime_dispatch_entry_kinds = {
    f"0x{va:08X}": by_va[va].get("entry_kind", "unknown")
    for va in runtime_dispatch_seeds
}
if any(kind != "start" for kind in runtime_dispatch_entry_kinds.values()):
    raise SystemExit("RUNTIME_DISPATCH_SEED_FAIL: observed target must remain a function start")
eh3_seed_aliases = {
    f"0x{va:08X}": by_va[va].get("entry_kind", "unknown")
    for va in eh3_funclet_seeds
}
if any(kind not in {"start", "alias"} for kind in eh3_seed_aliases.values()):
    raise SystemExit("EH3_SEED_FAIL: unexpected catalog entry_kind")
shared_alias_entry_kinds = {
    f"0x{va:08X}": by_va[va].get("entry_kind", "unknown")
    for va in shared_epilog_vas
}
if any(kind != "alias" for kind in shared_alias_entry_kinds.values()):
    raise SystemExit("SHARED_EPILOG_ALIAS_FAIL: alias seed catalog entry_kind mismatch")
shared_block_seed_rows_by_va = {
    int(row["va"], 16): row for row in shared_block_rows
}
shared_block_entry_kinds = {
    f"0x{va:08X}": by_va[va].get("entry_kind", "unknown")
    for va in shared_block_vas
}
shared_block_entry_kind_failures = []
for va, actual_kind in shared_block_entry_kinds.items():
    seed_row = shared_block_seed_rows_by_va[int(va, 16)]
    allowed_kinds = {"alias"}
    # A CALL-return continuation can also be emitted as an independently
    # recovered CFG function start. The pinned PE return-site proof is the
    # only permitted exception; ordinary shared-block seeds remain aliases.
    if seed_row.get("call_return_evidence"):
        allowed_kinds.add("start")
    if actual_kind not in allowed_kinds:
        shared_block_entry_kind_failures.append(
            f"{va}: actual={actual_kind!r} allowed={sorted(allowed_kinds)!r}"
        )
if shared_block_entry_kind_failures:
    raise SystemExit(
        "SHARED_BLOCK_ALIAS_FAIL: block seed catalog entry_kind mismatch: " +
        repr(shared_block_entry_kind_failures)
    )

def lifted_span_size(row):
    """Return the PE-byte-verified span for this dispatch entry.

    Some CFG aliases are interior basic-block entries. The catalog's nominal
    row size can stop at the first instruction (for example 0x00534413), while
    the alias manifest proves a longer contiguous instruction sequence. Lift
    the full proven span so the guest does not fall off the registered entry
    immediately after its first instruction.
    """
    lo = int(row["address"])
    size = int(row["size"])
    alias_seed = shared_block_seed_rows_by_va.get(lo)
    if alias_seed is not None:
        size = max(size, int(alias_seed["size_bytes"]))
    return size


def bounded_instructions(row):
    lo = int(row["address"])
    hi = max(int(row["end"]), lo + lifted_span_size(row))
    found = {}
    for block in row.get("blocks", []):
        for ins in block.get("instructions", []):
            ea = int(ins["address"])
            if lo <= ea < hi:
                found[ea] = ins
    return [found[ea] for ea in sorted(found)]

reachable, pending = set(), list(seeds)
indirect = 0
direct_refs = 0
target_counts = Counter()
indirect_sites = []
while pending:
    va = pending.pop()
    if va in reachable:
        continue
    row = by_va.get(va)
    if row is None:
        raise SystemExit(f"CLOSURE_FAIL: direct target {va:#010x} absent from start catalog")
    reachable.add(va)
    for ins in bounded_instructions(row):
        if ins["mnemonic"] != "call":
            continue
        operand = ins["op_str"].strip()
        if re.fullmatch(r"0x[0-9a-fA-F]+", operand):
            target = int(operand, 16)
            if 0x00401000 <= target < 0x00552000:
                direct_refs += 1
                target_counts[target] += 1
                if target not in reachable:
                    pending.append(target)
        else:
            indirect += 1
            indirect_sites.append({
                "caller_va": f"0x{va:08X}",
                "site_va": f"0x{int(ins['address']):08X}",
                "operand": operand,
                "mnemonic": ins["mnemonic"],
            })

if len(reachable) < len(seeds):
    raise SystemExit("CLOSURE_FAIL: empty direct-call closure")
targets = sorted(reachable)
target_file = Path("build/closure/targets.txt")
target_file.write_text("".join(f"0x{x:08X}\n" for x in targets), encoding="utf-8")

sys.path.insert(0, str(root / "third_party/pcrecomp/tools/lift"))
import lift32_cpu_xenon as lx
pe = pefile.PE(str(exe), fast_load=True)
lx.IMAGE_BASE = pe.OPTIONAL_HEADER.ImageBase
image_size = pe.OPTIONAL_HEADER.SizeOfImage
def read_va(va, size):
    return pe.get_data(va - lx.IMAGE_BASE, size)
reloc_vas = set()
try:
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_BASERELOC"]])
    for block in getattr(pe, "DIRECTORY_ENTRY_BASERELOC", []):
        for entry in block.entries:
            if entry.type == 3:
                reloc_vas.add((lx.IMAGE_BASE + entry.rva) & 0xFFFFFFFF)
except Exception as exc:
    raise SystemExit(f"RELOC_PARSE_FAIL: {exc}")
lifter = lx.Lifter(None, image_size, read_va)
lifter.reloc_vas = reloc_vas

chunks = ['/* AUTO-GENERATED; direct-call closure only. */',
          '#include "recomp_pcrecomp_abi_guestmem.h"', ""]
safe, todo, errors = [], [], []
todo_mnemonics = Counter()
for va in targets:
    row = by_va[va]
    size = lifted_span_size(row)
    raw = read_va(va, size)
    if len(raw) != size:
        errors.append({"va": f"0x{va:08X}", "error": "truncated PE bytes"})
        continue
    try:
        body = lifter.lift_function(raw, va)
    except Exception as exc:
        errors.append({"va": f"0x{va:08X}", "error": f"{type(exc).__name__}: {exc}"})
        continue
    markers = re.findall(r'RECOMP_TODO\(0x[0-9A-Fa-f]+u?,\s*"([^"]*)"', body)
    if markers:
        todo.append({"va": f"0x{va:08X}", "todo_count": len(markers), "instructions": markers[:20]})
        todo_mnemonics.update(markers)
        continue
    chunks.extend([body, ""])
    safe.append(va)

# Keep every zero-TODO function reachable by the isolated closure-link
# probe. The anchor only takes function addresses; it never calls guest code.
chunks.extend([
    "",
    "typedef void (*StrongholdLiftedClosureFunction)(CPU *);",
    "static StrongholdLiftedClosureFunction volatile stronghold_lifted_closure_functions[] = {",
])
for va in safe:
    chunks.append(f"    L_{va:08X},")
chunks.extend([
    "};",
    "uint32_t stronghold_hd_full_closure_anchor(void) {",
    "    volatile uintptr_t checksum = 0u;",
    "    const size_t count = sizeof(stronghold_lifted_closure_functions) / sizeof(stronghold_lifted_closure_functions[0]);",
    "    for (size_t i = 0u; i < count; ++i) checksum ^= (uintptr_t)stronghold_lifted_closure_functions[i];",
    "    return checksum != UINTPTR_MAX ? (uint32_t)count : 0u;",
    "}",
    "",
])
c_path = Path("build/closure/closure_safe.c")
c_bytes = "\n".join(chunks).encode("utf-8")
c_path.write_bytes(c_bytes)
list_path = Path("build/closure/closure_safe_list.h")
list_path.write_text(
    "/* AUTO-GENERATED; only functions with zero RECOMP_TODO. */\n#define LIFTED_FUNCS(X) \\\n" +
    " \\\n".join(f"    X({va:08X})" for va in safe) + "\n",
    encoding="utf-8")
report = {
    "schema_version": 1,
    "source_sha256": hashlib.sha256(exe.read_bytes()).hexdigest(),
    "pcrecomp_revision": "904ac3129d0c9d05efbeec19a1dce6abbe7f5d26",
    "seed_vas": [f"0x{x:08X}" for x in seeds],
    "seed_entry_kinds": seed_entry_kinds,
    "seh_handler_seed_vas": [f"0x{x:08X}" for x in seh_handler_seeds],
    "runtime_dispatch_seed_manifest": {
        "seed_count": len(runtime_dispatch_seeds),
        "seed_vas": [f"0x{x:08X}" for x in runtime_dispatch_seeds],
        "entry_kinds": runtime_dispatch_entry_kinds,
        "runtime_evidence": [
            {
                "workflow_run_id": 48312993803,
                "source_commit": "d6f8430d67f40a625e866744d029bb6883021a37",
                "caller_guest_va": "0x00547F44",
                "dispatch_fault_target": "0x0054E226",
                "exception_code": "0xE0000003",
                "classification": "PE32 delay-load thunk: CALL 0x0053163D then JMP [0x0063FDF0]"
            },
            {
                "workflow_run_id": 48315765469,
                "source_commit": "183e3e5697c8e3196b4d771fec1340fdf694f108",
                "caller_guest_va": "0x00547F44",
                "dispatch_fault_target": "0x0054E201",
                "exception_code": "0xE0000003",
                "classification": "PE32 delay-load thunk: CALL 0x0053163D then JMP [0x0063FDE8]"
            },
            {
                "workflow_run_id": 48352646253,
                "source_commit": "8e0a6ffedada4250562aa20819a3e92e5b102b7b",
                "caller_guest_va": "0x00550E20",
                "branch_site_va": "0x00550E25",
                "branch_bytes": "e97631f8ff",
                "dispatch_fault_target": "0x004D3FA0",
                "exception_code": "0xE0000003",
                "classification": "PE32 CRT C++ initializer tail-call: initializer 0x00550E20 JMPs to function start 0x004D3FA0"
            },
            {
                "workflow_run_id": 48341233303,
                "source_commit": "0f8badacce1071e01e9b1b5eba83f15cf6577772",
                "caller_guest_va": "0x0053EDB6",
                "dispatch_fault_target": "0x00550E66",
                "exception_code": "0xE0000003",
                "classification": "PE32 TLS-returned callback: TlsGetValue call at 0x0053EDB4 followed by CALL EAX at 0x0053EDB6"
            },
            {
                "workflow_run_id": 48372471830,
                "source_commit": "131ddad51a74e8a833826abcee73789cb5139736",
                "caller_guest_va": "0x0053EE69",
                "resolver_guest_va": "0x0053EE07",
                "callback_load_site_va": "0x0053EE33",
                "callback_load_bytes": "8b80fc010000",
                "dispatch_fault_target": "0x00551784",
                "exception_code": "0xE0000003",
                "classification": "PE32 CRT callback: object+0x1FC is loaded then called through EAX at 0x0053EE69; Xenia observed target 0x00551784"
            },
            {
                "workflow_run_id": 48372471830,
                "source_commit": "131ddad51a74e8a833826abcee73789cb5139736",
                "caller_guest_va": "0x00551789",
                "branch_site_va": "0x00551789",
                "branch_bytes": "e9c269f0ff",
                "derived_target_va": "0x00458150",
                "classification": "PE32 this-adjustor thunk: 0x00551784 unconditionally JMPs to independently recovered function start 0x00458150"
            },
            {
                "workflow_run_id": 48376216654,
                "source_commit": "ccd8e757c96ec924f7733360f4380902fabe5522",
                "caller_guest_va": "0x005382D7",
                "resolver_guest_va": "0x0053EE07",
                "resolver_call_site_va": "0x005382D1",
                "resolver_call_bytes": "e8316b0000",
                "callback_call_bytes": "ffd0",
                "dispatch_fault_target": "0x00551770",
                "exception_code": "0xE0000003",
                "classification": "PE32 returned CRT callback: helper 0x0053EE07 returns EAX=0x00551770 at 0x005382D1; caller invokes it with CALL EAX at 0x005382D7"
            },
            {
                "workflow_run_id": 48376216654,
                "source_commit": "ccd8e757c96ec924f7733360f4380902fabe5522",
                "branch_site_va": "0x00551775",
                "branch_bytes": "e926adf0ff",
                "derived_target_va": "0x0045C4A0",
                "classification": "PE32 adjustor thunk 0x00551770 moves ECX=0x00D059B0 and JMPs to the already zero-TODO-lifted RET function 0x0045C4A0"
            },
            {
                "workflow_run_id": 48379636914,
                "source_commit": "55a7560a0d1183bd876815015ea26c249b465ad6",
                "caller_guest_va": "0x005382D7",
                "resolver_guest_va": "0x0053EE07",
                "resolver_call_site_va": "0x005382D1",
                "resolver_call_bytes": "e8316b0000",
                "callback_call_bytes": "ffd0",
                "dispatch_fault_target": "0x00551760",
                "exception_code": "0xE0000003",
                "classification": "PE32 returned CRT callback: helper 0x0053EE07 returns EAX=0x00551760; caller invokes it with CALL EAX at 0x005382D7"
            },
            {
                "workflow_run_id": 48379636914,
                "source_commit": "55a7560a0d1183bd876815015ea26c249b465ad6",
                "branch_site_va": "0x00551765",
                "branch_bytes": "e93631f0ff",
                "derived_target_va": "0x004548A0",
                "classification": "PE32 adjustor thunk 0x00551760 moves ECX=0x00C673A0 and JMPs to recovered 14-byte function 0x004548A0"
            },
            {
                "workflow_run_id": 48381973371,
                "source_commit": "19e14d9692e0a3548c7ff83fdfe8ec5fec405b6a",
                "caller_guest_va": "0x005382D7",
                "resolver_guest_va": "0x0053EE07",
                "resolver_call_site_va": "0x005382D1",
                "resolver_call_bytes": "e8316b0000",
                "callback_call_bytes": "ffd0",
                "dispatch_fault_target": "0x00551750",
                "exception_code": "0xE0000003",
                "classification": "PE32 returned CRT callback: helper 0x0053EE07 returned EAX=0x00551750; caller invoked it with CALL EAX at 0x005382D7"
            },
            {
                "workflow_run_id": 48381973371,
                "source_commit": "19e14d9692e0a3548c7ff83fdfe8ec5fec405b6a",
                "branch_site_va": "0x00551755",
                "branch_bytes": "e946adf0ff",
                "derived_target_va": "0x0045C4A0",
                "classification": "PE32 adjustor thunk 0x00551750 moves ECX=0x009DDE20 and jumps to already zero-TODO-lifted RET function 0x0045C4A0"
            },
            {
                "workflow_run_id": 48384732634,
                "source_commit": "4dcadcdfbb570b55fb3672c5b4f47f73a6b22d0b",
                "caller_guest_va": "0x005382D7",
                "resolver_guest_va": "0x0053EE07",
                "resolver_call_site_va": "0x005382D1",
                "resolver_call_bytes": "e8316b0000",
                "callback_call_bytes": "ffd0",
                "dispatch_fault_target": "0x00551740",
                "exception_code": "0xE0000003",
                "classification": "PE32 returned CRT callback: helper 0x0053EE07 returned EAX=0x00551740; caller invoked it with CALL EAX at 0x005382D7"
            },
            {
                "workflow_run_id": 48384732634,
                "source_commit": "4dcadcdfbb570b55fb3672c5b4f47f73a6b22d0b",
                "branch_site_va": "0x00551745",
                "branch_bytes": "e90670ebff",
                "derived_target_va": "0x00408750",
                "classification": "PE32 adjustor thunk 0x00551740 moves ECX=0x013D5398 and JMPs to the five-byte branch veneer 0x00408750"
            },
            {
                "workflow_run_id": 48384732634,
                "source_commit": "4dcadcdfbb570b55fb3672c5b4f47f73a6b22d0b",
                "branch_site_va": "0x00408750",
                "branch_bytes": "e94bfcffff",
                "derived_target_va": "0x004083A0",
                "classification": "PE32 five-byte JMP veneer 0x00408750 reaches the separate 25-byte function 0x004083A0"
            },
            {
                "workflow_run_id": 48387428740,
                "source_commit": "8d3d0032f142833c936ddbafbd7695e04d414257",
                "caller_guest_va": "0x005382D7",
                "resolver_guest_va": "0x0053EE07",
                "resolver_call_site_va": "0x005382D1",
                "resolver_call_bytes": "e8316b0000",
                "callback_call_bytes": "ffd0",
                "dispatch_fault_target": "0x00551730",
                "exception_code": "0xE0000003",
                "classification": "PE32 returned CRT callback: helper 0x0053EE07 returned EAX=0x00551730; caller invoked it with CALL EAX at 0x005382D7"
            },
            {
                "workflow_run_id": 48387428740,
                "source_commit": "8d3d0032f142833c936ddbafbd7695e04d414257",
                "branch_site_va": "0x00551735",
                "branch_bytes": "e96631f0ff",
                "derived_target_va": "0x004548A0",
                "classification": "PE32 adjustor thunk 0x00551730 moves ECX=0x016234D8 and JMPs to the already zero-TODO-lifted function 0x004548A0"
            },
            {
                "workflow_run_id": 48593155907,
                "source_commit": "36d1a2715a4a78d3cbdc90f4f927a428b718a4cd",
                "caller_guest_va": "0x005382D7",
                "resolver_guest_va": "0x0053EE07",
                "resolver_call_site_va": "0x005382D1",
                "resolver_call_bytes": "e8316b0000",
                "callback_call_bytes": "ffd0",
                "dispatch_fault_target": "0x00551720",
                "exception_code": "0xE0000003",
                "classification": "PE32 returned CRT callback: helper 0x0053EE07 returned EAX=0x00551720; caller invoked it with CALL EAX at 0x005382D7"
            },
            {
                "workflow_run_id": 48593155907,
                "source_commit": "36d1a2715a4a78d3cbdc90f4f927a428b718a4cd",
                "branch_site_va": "0x00551725",
                "branch_bytes": "e976adf0ff",
                "derived_target_va": "0x0045C4A0",
                "classification": "PE32 adjustor thunk 0x00551720 moves ECX=0x009DC628 and JMPs to the already zero-TODO-lifted function 0x0045C4A0"
            },
            {
                "workflow_run_id": 48596202241,
                "source_commit": "45447d049592ca4c8c7aeec168bf14198a0adc52",
                "caller_guest_va": "0x005382D7",
                "resolver_guest_va": "0x0053EE07",
                "resolver_call_site_va": "0x005382D1",
                "resolver_call_bytes": "e8316b0000",
                "callback_call_bytes": "ffd0",
                "dispatch_fault_target": "0x00551710",
                "exception_code": "0xE0000003",
                "classification": "PE32 returned CRT callback: helper 0x0053EE07 returned EAX=0x00551710; caller invoked it with CALL EAX at 0x005382D7"
            },
            {
                "workflow_run_id": 48596202241,
                "source_commit": "45447d049592ca4c8c7aeec168bf14198a0adc52",
                "branch_site_va": "0x00551715",
                "branch_bytes": "e986adf0ff",
                "derived_target_va": "0x0045C4A0",
                "classification": "PE32 adjustor thunk 0x00551710 moves ECX=0x009E02F8 and JMPs to the already zero-TODO-lifted function 0x0045C4A0"
            },
            {
                "workflow_run_id": 48618495327,
                "source_commit": "206b893e020d62034846825ec59749d2ebd4452c",
                "caller_guest_va": "0x005382D7",
                "resolver_guest_va": "0x0053EE07",
                "resolver_call_site_va": "0x005382D1",
                "resolver_call_bytes": "e8316b0000",
                "callback_call_bytes": "ffd0",
                "dispatch_fault_target": "0x00551700",
                "exception_code": "0xE0000003",
                "classification": "PE32 returned CRT callback: helper 0x0053EE07 returned EAX=0x00551700; caller invoked it with CALL EAX at 0x005382D7"
            },
            {
                "workflow_run_id": 48618495327,
                "source_commit": "206b893e020d62034846825ec59749d2ebd4452c",
                "branch_site_va": "0x00551705",
                "branch_bytes": "e996adf0ff",
                "derived_target_va": "0x0045C4A0",
                "classification": "PE32 adjustor thunk 0x00551700 moves ECX=0x008D1918 and JMPs to the already zero-TODO-lifted function 0x0045C4A0"
            },
            {
                "workflow_run_id": 48620926601,
                "source_commit": "0f1bc68549b612722c2d9a6d420595bf692b689b",
                "caller_guest_va": "0x005382D7",
                "resolver_guest_va": "0x0053EE07",
                "resolver_call_site_va": "0x005382D1",
                "resolver_call_bytes": "e8316b0000",
                "callback_call_bytes": "ffd0",
                "dispatch_fault_target": "0x005516F0",
                "exception_code": "0xE0000003",
                "classification": "PE32 returned CRT callback: helper 0x0053EE07 returned EAX=0x005516F0; caller invoked it with CALL EAX at 0x005382D7"
            },
            {
                "workflow_run_id": 48620926601,
                "source_commit": "0f1bc68549b612722c2d9a6d420595bf692b689b",
                "branch_site_va": "0x005516F5",
                "branch_bytes": "e9a6adf0ff",
                "derived_target_va": "0x0045C4A0",
                "classification": "PE32 adjustor thunk 0x005516F0 moves ECX=0x0092D800 and JMPs to the already zero-TODO-lifted function 0x0045C4A0"
            }
        ]
    },
    "eh3_seed_manifest": {
        "schema": eh3_seed_manifest.get("schema"),
        "source_audit_workflow_run": eh3_seed_manifest.get("input", {}).get("audit_workflow_run"),
        "source_audit_artifact_id": eh3_seed_manifest.get("input", {}).get("audit_artifact_id"),
        "seed_count": len(eh3_funclet_seeds),
        "seed_vas": [f"0x{x:08X}" for x in eh3_funclet_seeds],
        "entry_kinds": eh3_seed_aliases
    },
    "crt_seed_manifest": {
        "schema": crt_seed_manifest.get("schema"),
        "seed_count": len(crt_seed_vas),
        "seed_vas": [f"0x{x:08X}" for x in crt_seed_vas],
        "entry_kinds": {f"0x{x:08X}": by_va[x].get("entry_kind", "unknown") for x in crt_seed_vas},
        "evidence": [row.get("evidence", "") for row in crt_seed_rows],
        "thunk_bytes": crt_fallback_seed.get("bytes"),
        "thunk_size_bytes": crt_fallback_seed.get("size_bytes"),
        "initializer_table_va": crt_init_table.get("va"),
        "initializer_table_entries": list(crt_init_table.get("entries", [])),
        "initializer_seed_vas": [row.get("va") for row in crt_init_rows],
        "cleanup_funclet_seed_vas": [row.get("va") for row in crt_cleanup_rows]
    },
    "crt_cpp_init_table_manifest": {
        "schema": cpp_init_table.get("schema"),
        "table_start_va": cpp_init_table.get("table_start_va"),
        "first_callable_slot_va": cpp_init_table.get("first_callable_slot_va"),
        "end_exclusive_va": cpp_init_table.get("end_exclusive_va"),
        "pointer_size_bytes": cpp_init_table.get("pointer_size_bytes"),
        "slot_count": len(cpp_table_values),
        "null_slots": [f"0x{cpp_table_start:08X}"],
        "target_count": len(crt_cpp_init_vas),
        "table_bytes_sha256": hashlib.sha256(cpp_table_bytes).hexdigest(),
        "seed_vas": [f"0x{x:08X}" for x in crt_cpp_init_vas],
        "entry_kinds": {f"0x{x:08X}": by_va[x].get("entry_kind", "unknown") for x in crt_cpp_init_vas},
        "runtime_evidence": cpp_init_table.get("runtime_evidence", {}),
        "dispatch_loop": cpp_init_table.get("dispatch_loop", {})
    },
    "shared_epilog_alias_manifest": {
        "schema": shared_epilog_manifest.get("schema"),
        "seed_count": len(shared_epilog_vas),
        "seed_vas": [f"0x{x:08X}" for x in shared_epilog_vas],
        "entry_kinds": shared_alias_entry_kinds,
        "host_vas": [row.get("host_va") for row in shared_epilog_rows],
        "dispatch_table_vas": [row.get("dispatch_table_va") for row in shared_epilog_rows],
        "evidence": [row.get("evidence", "") for row in shared_epilog_rows]
    },
    "shared_block_alias_manifest": {
        "schema": shared_block_manifest.get("schema"),
        "seed_count": len(shared_block_vas),
        "seed_vas": [f"0x{x:08X}" for x in shared_block_vas],
        "entry_kinds": shared_block_entry_kinds,
        "host_vas": [row.get("host_va") for row in shared_block_rows],
        "evidence": [row.get("evidence", "") for row in shared_block_rows]
    },
    "closure": {
        "reachable_start_rows": len(reachable),
        "direct_call_references": direct_refs,
        "unique_direct_targets": len(target_counts),
        "indirect_call_sites": indirect,
        "indirect_call_records": indirect_sites,
        "static_indirect_resolution": {
            "resolved_sites": static_indirect_report.get("resolved_sites", 0),
            "resolved_unique_targets": static_indirect_report.get("resolved_unique_targets", 0),
            "resolved_shape_counts": static_indirect_report.get("resolved_shape_counts", {}),
            "unresolved_sites": static_indirect_report.get("unresolved_sites", 0)
        },
        "parallel_dispatch_table": {
            "table_base_va": parallel_dispatch_report.get("dispatch", {}).get("table_base_va"),
            "table_slots": parallel_dispatch_report.get("dispatch", {}).get("table_slots"),
            "unique_callable_targets": parallel_dispatch_report.get("dispatch", {}).get("unique_callable_targets"),
            "seeded_unique_targets": len(parallel_dispatch_targets),
            "index_domain_status": parallel_dispatch_report.get("dispatch", {}).get("index_domain_status")
        }
    },
    "lift": {
        "attempted": len(targets),
        "zero_todo_functions": len(safe),
        "todo_functions": len(todo),
        "exception_functions": len(errors),
        "generated_c_bytes": len(c_bytes),
        "generated_c_sha256": hashlib.sha256(c_bytes).hexdigest(),
        "todo_mnemonic_counts": dict(todo_mnemonics),
        "todo_examples": todo[:100],
        "exception_examples": errors[:100],
        "safe_function_vas": [f"0x{x:08X}" for x in safe]
    },
    "status": "LIFT_COVERAGE_ONLY_NOT_DIFFERENTIAL_NOT_PRODUCTION_LINKED"
}
Path("build/closure/closure-lift-report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
print(json.dumps({k: report[k] for k in ("closure", "lift", "status") if k != "lift"}, indent=2))
print("CLOSURE_ROWS", len(reachable))
print("LIFT_ZERO_TODO", len(safe))
print("LIFT_TODO_FUNCTIONS", len(todo))
print("LIFT_EXCEPTION_FUNCTIONS", len(errors))
safe_set = set(safe)
todo_by_va = {int(item["va"], 16): item for item in todo}
for handler_va in seh_handler_seeds:
    label = f"SEH_HANDLER_0x{handler_va:08X}"
    if handler_va in safe_set:
        print(label, "ZERO_TODO")
    elif handler_va in todo_by_va:
        print(label, "TODO", todo_by_va[handler_va]["todo_count"])
    else:
        print(label, "LIFT_EXCEPTION_OR_MISSING")
eh3_status = Counter()
for eh3_va in eh3_funclet_seeds:
    label = f"EH3_SEED_0x{eh3_va:08X}"
    if eh3_va in safe_set:
        eh3_status["ZERO_TODO"] += 1
        print(label, "ZERO_TODO")
    elif eh3_va in todo_by_va:
        eh3_status["TODO"] += 1
        print(label, "TODO", todo_by_va[eh3_va]["todo_count"])
    else:
        eh3_status["LIFT_EXCEPTION_OR_MISSING"] += 1
        print(label, "LIFT_EXCEPTION_OR_MISSING")
print("EH3_SEED_STATUS", json.dumps(dict(eh3_status), sort_keys=True))
if not safe:
    raise SystemExit("LIFT_FAIL: no function translated without TODO markers")
PY

