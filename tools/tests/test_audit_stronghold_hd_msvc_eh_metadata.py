#!/usr/bin/env python3
from __future__ import annotations

import importlib.util
import struct
import sys
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "research" / "audit_stronghold_hd_msvc_eh_metadata.py"
spec = importlib.util.spec_from_file_location("audit_msvc_eh", SCRIPT)
module = importlib.util.module_from_spec(spec)
assert spec and spec.loader
sys.modules[spec.name] = module
spec.loader.exec_module(module)


def build_fixture():
    # Two PE32 sections: .text at VA 0x00536000 and .rdata at VA 0x00563000.
    data = bytearray(0x800)
    data[0:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x80)
    data[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<H", data, 0x84, 0x014C)
    struct.pack_into("<H", data, 0x86, 2)
    struct.pack_into("<H", data, 0x94, 0xE0)
    optional = 0x98
    struct.pack_into("<H", data, optional, 0x010B)
    struct.pack_into("<I", data, optional + 28, 0x00400000)
    sections = optional + 0xE0
    # .text: RVA 0x136000, raw offset 0x400, raw size 0x200
    data[sections:sections + 8] = b".text\0\0\0"
    struct.pack_into("<IIII", data, sections + 8, 0x200, 0x136000, 0x200, 0x400)
    # .rdata: RVA 0x163000, raw offset 0x600, raw size 0x200
    r = sections + 40
    data[r:r + 8] = b".rdata\0\0"
    struct.pack_into("<IIII", data, r + 8, 0x200, 0x163000, 0x200, 0x600)

    image_base = 0x00400000
    text_va = 0x00536000
    rdata_va = 0x00563000
    func_info = rdata_va
    unwind = rdata_va + 0x40
    try_map = rdata_va + 0x60
    handlers = rdata_va + 0x80
    type_desc = rdata_va + 0xA0
    funclet1 = text_va + 0x100
    funclet2 = text_va + 0x110
    raw_rdata = 0x600

    struct.pack_into("<8I", data, raw_rdata, 0x19930522, 1, unwind, 1, try_map, 0, 0, 0)
    struct.pack_into("<4I", data, raw_rdata + 0x40, 0xFFFFFFFF, 0, 0, funclet1)
    struct.pack_into("<5I", data, raw_rdata + 0x60, 0, 0, 1, 1, handlers)
    struct.pack_into("<4I", data, raw_rdata + 0x80, 0x40, type_desc, 0, funclet2)

    # mov eax,imm32 ; jmp rel32 to the locked common handler address.
    pattern_offset = 0x410
    pattern_va = text_va + 0x10
    struct.pack_into("<B", data, pattern_offset, 0xB8)
    struct.pack_into("<I", data, pattern_offset + 1, func_info)
    struct.pack_into("<B", data, pattern_offset + 5, 0xE9)
    jmp_va = pattern_va + 5
    displacement = module.LOCKED_HANDLER_VA - (jmp_va + 5)
    struct.pack_into("<i", data, pattern_offset + 6, displacement)
    return bytes(data)


def test_synthetic_eh3_graph():
    report = module.audit_pe32(
        build_fixture(), expected_sha256=None, expected_handler_thunks=1
    )
    assert report["handler_thunk_count"] == 1
    assert report["unique_func_info_count"] == 1
    assert report["max_state_observed"] == 1
    assert report["unwind_map_entry_count"] == 1
    assert report["try_block_count"] == 1
    assert report["catch_handler_count"] == 1
    assert report["ip_to_state_entry_count"] == 0
    assert report["acceptance"].endswith("NO_HANDLER_EXECUTION_OR_RUNTIME_BINDING")


def test_rejects_wrong_image_hash():
    fixture = build_fixture()
    try:
        module.audit_pe32(fixture, expected_sha256="0" * 64, expected_handler_thunks=1)
    except module.AuditError as exc:
        assert "SHA-256 mismatch" in str(exc)
    else:
        raise AssertionError("wrong executable hash must fail closed")


def test_rejects_bad_funcinfo_magic():
    fixture = bytearray(build_fixture())
    struct.pack_into("<I", fixture, 0x600, 0x19930521)
    try:
        module.audit_pe32(bytes(fixture), expected_sha256=None, expected_handler_thunks=1)
    except module.AuditError as exc:
        assert "unsupported magic" in str(exc)
    else:
        raise AssertionError("unsupported compiler metadata must fail closed")


def test_rejects_handler_thunk_with_unmapped_funcinfo():
    fixture = bytearray(build_fixture())
    # Replace the FuncInfo immediate in the mov eax,imm32 sequence.
    struct.pack_into("<I", fixture, 0x411, 0x00600000)
    try:
        module.audit_pe32(bytes(fixture), expected_sha256=None)
    except module.AuditError as exc:
        assert "non-.rdata FuncInfo" in str(exc)
    else:
        raise AssertionError("FuncInfo pointer outside .rdata must fail closed")


test_synthetic_eh3_graph()
test_rejects_wrong_image_hash()
test_rejects_bad_funcinfo_magic()
test_rejects_handler_thunk_with_unmapped_funcinfo()
print("PASS: MSVC EH3 metadata audit parser and fail-closed tests")


def test_rejects_non_x86_eh3_extensions():
    for field_offset, value in ((0x614, 1), (0x618, 0x005630B0), (0x61C, 0x005630A0)):
        fixture = bytearray(build_fixture())
        struct.pack_into("<I", fixture, field_offset, value)
        try:
            module.audit_pe32(
                bytes(fixture), expected_sha256=None, expected_handler_thunks=1
            )
        except module.AuditError as exc:
            assert "unsupported x86 EH metadata extensions" in str(exc)
        else:
            raise AssertionError("non-supported x86 FuncInfo extension must fail closed")


test_rejects_non_x86_eh3_extensions()
