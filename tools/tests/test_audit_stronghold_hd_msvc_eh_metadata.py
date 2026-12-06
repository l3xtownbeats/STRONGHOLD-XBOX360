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


def build_fixture() -> bytes:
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
    data[sections:sections + 8] = b".text\0\0\0"
    struct.pack_into("<IIII", data, sections + 8, 0x200, 0x136000, 0x200, 0x400)
    r = sections + 40
    data[r:r + 8] = b".rdata\0\0"
    struct.pack_into("<IIII", data, r + 8, 0x200, 0x163000, 0x200, 0x600)

    text_va = 0x00536000
    rdata_va = 0x00563000
    func_info = rdata_va
    unwind = rdata_va + 0x40
    try_map = rdata_va + 0x60
    handlers = rdata_va + 0x80
    type_desc = rdata_va + 0xA0
    estype_list = rdata_va + 0xB0
    estype_array = rdata_va + 0xC0
    funclet1 = text_va + 0x100
    funclet2 = text_va + 0x110
    raw = 0x600

    # Nine DWORDs: magic, maxState, pUnwindMap, nTryBlocks,
    # pTryBlockMap, nIPMapEntries, pIPtoStateMap, pESTypeList, EHFlags.
    struct.pack_into(
        "<9I", data, raw,
        0x19930522, 1, unwind, 1, try_map, 0, 0, estype_list, 1
    )
    struct.pack_into("<2I", data, raw + 0x40, 0xFFFFFFFF, funclet1)
    struct.pack_into("<5I", data, raw + 0x60, 0, 0, 1, 1, handlers)
    struct.pack_into("<4I", data, raw + 0x80, 0x40, type_desc, 0, funclet2)
    struct.pack_into("<2I", data, raw + 0xB0, 1, estype_array)
    struct.pack_into("<4I", data, raw + 0xC0, 0, type_desc, 0, 0)
    # TypeDescriptor is two pointer fields plus a NUL name byte.
    data[raw + 0xA0:raw + 0xA9] = b"\0" * 9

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


def audit_fixture(data: bytes):
    return module.audit_pe32(
        data, expected_sha256=None, expected_handler_thunks=1
    )


def test_synthetic_full_x86_vc8_func_info():
    report = audit_fixture(build_fixture())
    assert report["handler_thunk_count"] == 1
    assert report["unique_func_info_count"] == 1
    assert report["max_state_observed"] == 1
    assert report["unwind_map_entry_count"] == 1
    assert report["try_block_count"] == 1
    assert report["catch_handler_count"] == 1
    assert report["ip_to_state_entry_count"] == 0
    assert report["estype_list_count"] == 1
    assert report["eh_flags_or"] == 1
    assert report["layout"]["func_info_bytes"] == 36
    assert report["acceptance"].endswith("NO_HANDLER_EXECUTION_OR_RUNTIME_BINDING")


def test_rejects_wrong_image_hash():
    try:
        module.audit_pe32(
            build_fixture(), expected_sha256="0" * 64, expected_handler_thunks=1
        )
    except module.AuditError as exc:
        assert "SHA-256 mismatch" in str(exc)
    else:
        raise AssertionError("wrong executable hash must fail closed")


def test_rejects_bad_funcinfo_magic():
    fixture = bytearray(build_fixture())
    struct.pack_into("<I", fixture, 0x600, 0x19930521)
    try:
        audit_fixture(bytes(fixture))
    except module.AuditError as exc:
        assert "unsupported magic" in str(exc)
    else:
        raise AssertionError("unsupported compiler metadata must fail closed")


def test_rejects_handler_thunk_with_unmapped_funcinfo():
    fixture = bytearray(build_fixture())
    struct.pack_into("<I", fixture, 0x411, 0x00600000)
    try:
        audit_fixture(bytes(fixture))
    except module.AuditError as exc:
        assert "non-.rdata FuncInfo" in str(exc)
    else:
        raise AssertionError("FuncInfo pointer outside .rdata must fail closed")


def test_rejects_x86_ip_to_state_map():
    for offset, value in ((0x614, 1), (0x618, 0x005630B0)):
        fixture = bytearray(build_fixture())
        struct.pack_into("<I", fixture, offset, value)
        try:
            audit_fixture(bytes(fixture))
        except module.AuditError as exc:
            assert "IP-to-state map" in str(exc)
        else:
            raise AssertionError("x86 FuncInfo must reject IP-to-state map fields")


def test_rejects_unknown_eh_flags():
    fixture = bytearray(build_fixture())
    struct.pack_into("<I", fixture, 0x620, 0x80000000)
    try:
        audit_fixture(bytes(fixture))
    except module.AuditError as exc:
        assert "EHFlags contain unsupported bits" in str(exc)
    else:
        raise AssertionError("unknown EHFlags must fail closed")


def test_rejects_bad_estype_list_pointer_and_count():
    fixture = bytearray(build_fixture())
    struct.pack_into("<I", fixture, 0x61C, 0x00600000)
    try:
        audit_fixture(bytes(fixture))
    except module.AuditError as exc:
        assert "unmapped PE virtual range in .rdata" in str(exc)
    else:
        raise AssertionError("unmapped ESTypeList must fail closed")

    fixture = bytearray(build_fixture())
    struct.pack_into("<I", fixture, 0x6B0, 0xFFFFFFFF)
    try:
        audit_fixture(bytes(fixture))
    except module.AuditError as exc:
        assert "ESTypeList count is invalid" in str(exc)
    else:
        raise AssertionError("negative ESTypeList count must fail closed")


def test_rejects_bad_estype_type_descriptor():
    fixture = bytearray(build_fixture())
    struct.pack_into("<I", fixture, 0x6C4, 0x00600000)
    try:
        audit_fixture(bytes(fixture))
    except module.AuditError as exc:
        assert "invalid TypeDescriptor" in str(exc)
    else:
        raise AssertionError("unmapped TypeDescriptor must fail closed")


test_synthetic_full_x86_vc8_func_info()
test_rejects_wrong_image_hash()
test_rejects_bad_funcinfo_magic()
test_rejects_handler_thunk_with_unmapped_funcinfo()
test_rejects_x86_ip_to_state_map()
test_rejects_unknown_eh_flags()
test_rejects_bad_estype_list_pointer_and_count()
test_rejects_bad_estype_type_descriptor()
print("PASS: full 36-byte MSVC VC8 x86 EH3 metadata audit and fail-closed tests")
