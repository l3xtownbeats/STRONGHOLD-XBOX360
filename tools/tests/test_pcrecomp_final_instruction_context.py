#!/usr/bin/env python3
"""Regression tests for PE32 section-table parsing in the final-context probe."""
from __future__ import annotations

import importlib.util
import struct
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "research" / "pcrecomp_final_instruction_context.py"
SPEC = importlib.util.spec_from_file_location("pcrecomp_context_probe", SCRIPT)
assert SPEC is not None and SPEC.loader is not None
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


def synthetic_pe32() -> bytes:
    image = bytearray(0x600)
    image[0:2] = b"MZ"
    struct.pack_into("<I", image, 0x3C, 0x80)
    image[0x80:0x84] = b"PE\0\0"
    coff = 0x84
    struct.pack_into("<H", image, coff + 0, 0x014C)  # IMAGE_FILE_MACHINE_I386
    struct.pack_into("<H", image, coff + 2, 1)       # NumberOfSections
    struct.pack_into("<H", image, coff + 16, 0xE0)   # SizeOfOptionalHeader
    opt = coff + 20
    struct.pack_into("<H", image, opt + 0, 0x010B)   # PE32
    struct.pack_into("<I", image, opt + 28, 0x00400000)
    section = opt + 0xE0
    image[section:section + 8] = b".text\0\0\0"
    struct.pack_into("<IIII", image, section + 8, 0x180, 0x1000, 0x200, 0x200)
    return bytes(image)


def test_crash_handler_is_included_in_probe_targets() -> None:
    assert 0x0053F3E0 in MODULE.TARGETS

def test_lowio_unwind_and_null_callback_targets_are_included() -> None:
    for target in (
        0x00530960, 0x00530A4E, 0x0047D010, 0x0047D05D,
        0x00464600, 0x00462F00, 0x00535706, 0x00536B14,
        0x00462D30, 0x004613A0, 0x005331AB, 0x00461210, 0x0053323C, 0x00536990,
    ):
        assert target in MODULE.TARGETS, hex(target)

def test_faulting_callback_path_gets_extended_disassembly() -> None:
    source = MODULE.__file__
    contents = open(source, encoding="utf-8").read()
    assert "after = 2048 if target == 0x0047D010 else (512 if target in (0x00464600, 0x00462F00, 0x00462D30, 0x004613A0, 0x005331AB, 0x00461210, 0x0053323C, 0x00536990, 0x00535706) else 96)" in contents


def test_coff_optional_header_size_is_read_from_offset_16() -> None:
    base, rows, machine, magic, optional_size, nt_offset = MODULE.parse_pe(
        synthetic_pe32()
    )
    assert base == 0x00400000
    assert machine == 0x014C
    assert magic == 0x010B
    assert optional_size == 0xE0
    assert nt_offset == 0x80
    assert len(rows) == 1
    assert rows[0]["name"] == ".text"
    assert rows[0]["rva"] == 0x1000
    assert rows[0]["vsize"] == 0x180
    assert rows[0]["raw_size"] == 0x200
    assert rows[0]["raw_offset"] == 0x200
    assert rows[0]["va_start"] == 0x00401000
    assert rows[0]["va_end"] == 0x00401200


def test_truncated_section_table_fails_closed() -> None:
    image = bytearray(synthetic_pe32())
    struct.pack_into("<H", image, 0x84 + 2, 2)
    try:
        MODULE.parse_pe(bytes(image[:0x190]))
    except SystemExit as exc:
        assert "TRUNCATED_SECTION_TABLE" in str(exc)
    else:
        raise AssertionError("truncated section table must fail closed")


def test_target_va_maps_to_file_offset_and_decodes_exactly() -> None:
    image = bytearray(synthetic_pe32())
    image[0x220:0x224] = bytes((0xFB, 0x6C, 0x6C, 0xC3))  # sti; insb; insb; ret
    data = bytes(image)
    base, rows, *_ = MODULE.parse_pe(data)
    target = 0x00401020
    section, raw = MODULE.map_target(data, base, rows, target)
    assert section is rows[0]
    assert raw == 0x220
    assert section["rva"] <= target - base < section["rva"] + section["raw_size"]
    md = MODULE.Cs(MODULE.CS_ARCH_X86, MODULE.CS_MODE_32)
    result = MODULE.disassemble_context(md, data, base, section, target)
    assert result["file_offset"] == 0x220
    assert result["target_decode_status"] == "PASS"
    decoded = result["instructions_from_target"]
    # Assert instruction boundaries by the raw bytes, not Capstone's
    # presentation aliases for privileged INSB/RET instructions.
    assert [row["bytes"] for row in decoded[:4]] == ["fb", "6c", "6c", "c3"], decoded
    assert [row["address"] for row in decoded[:4]] == [
        target, target + 1, target + 2, target + 3
    ], decoded


if __name__ == "__main__":
    test_crash_handler_is_included_in_probe_targets()
    test_lowio_unwind_and_null_callback_targets_are_included()
    test_faulting_callback_path_gets_extended_disassembly()
    test_coff_optional_header_size_is_read_from_offset_16()
    test_truncated_section_table_fails_closed()
    test_target_va_maps_to_file_offset_and_decodes_exactly()
    print("PASS: PE32 COFF/optional-header, VA mapping and target-boundary disassembly")
