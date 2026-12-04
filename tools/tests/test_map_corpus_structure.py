#!/usr/bin/env python3
"""Synthetic tests for MAP container/directory structural preflight."""
from __future__ import annotations
import importlib.util
import struct
import sys
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "research" / "audit_map_corpus_structure.py"
spec = importlib.util.spec_from_file_location("map_audit", SCRIPT)
assert spec and spec.loader
map_audit = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = map_audit
spec.loader.exec_module(map_audit)


def build_map(u4_size: int = 12, directory_size: int = 2036) -> bytes:
    """Create one minimal MAP container with a single raw section."""
    slots = {2036: 100, 3036: 150}[directory_size]
    preview_payload = b"P"
    preview_size = 12 + len(preview_payload)
    preview = struct.pack("<IIII", preview_size, 1, len(preview_payload), 0x12345678) + preview_payload
    description_payload = b"D"
    description = struct.pack("<IIIIII", 21, 0, 0, 1, len(description_payload), 0x87654321) + description_payload

    blocks = b""
    for size in (8, 28, 12):
        blocks += struct.pack("<I", size) + bytes([size & 0xFF]) * size
    if u4_size == 0:
        blocks += struct.pack("<I", 0)
    else:
        blocks += struct.pack("<I", u4_size) + bytes([0x44]) * u4_size
    blocks += struct.pack("<I", 0xAABBCCDD)

    section_payload = b"DATA"
    header = struct.pack("<III", directory_size, len(section_payload), 1)
    metadata = struct.pack("<IIIII", 155, 0, 0, 0, 0)
    arrays = bytearray(slots * 20)
    for array_index, value in enumerate((4, 4, 1001, 0, 0)):
        struct.pack_into("<I", arrays, array_index * slots * 4, value)
    directory = header + metadata + bytes(arrays) + struct.pack("<I", 0)
    assert len(directory) == directory_size
    return struct.pack("<I", 0xFFFFFFFF) + preview + description + blocks + directory + section_payload


def test_u4_variants_and_supported_directory_layouts() -> None:
    for u4 in (0, 4, 8, 12):
        parsed = map_audit.parse_map_bytes(build_map(u4_size=u4), f"u4-{u4}.map")
        assert parsed["section_count"] == 1
        assert parsed["section_ids"] == [1001]
        assert parsed["sections"][0]["stored_size"] == 4
    parsed = map_audit.parse_map_bytes(build_map(u4_size=12, directory_size=3036))
    assert parsed["directory_slots"] == 150


def test_invalid_magic_and_directory_size_are_rejected() -> None:
    valid = build_map()
    try:
        map_audit.parse_map_bytes(b"BAD!" + valid[4:])
    except map_audit.MapFormatError as exc:
        assert str(exc) == "invalid_map_magic"
    else:
        raise AssertionError("invalid magic was accepted")
    bad_directory = bytearray(valid)
    offset = map_audit.parse_map_bytes(valid)["directory_offset"]
    struct.pack_into("<I", bad_directory, offset, 2040)
    try:
        map_audit.parse_map_bytes(bytes(bad_directory))
    except map_audit.MapFormatError as exc:
        assert str(exc).startswith("unsupported_directory_size")
    else:
        raise AssertionError("invalid directory size was accepted")


def test_duplicate_ids_and_overlapping_sections_are_rejected() -> None:
    for duplicate in (True, False):
        data = bytearray(build_map())
        offset = map_audit.parse_map_bytes(bytes(data))["directory_offset"]
        slots = 100
        dsize, data_size, _ = struct.unpack_from("<III", data, offset)
        struct.pack_into("<III", data, offset, dsize, data_size + 4, 2)
        arrays = offset + 32
        second_id = 1001 if duplicate else 1002
        second_offset = 0 if duplicate else 2
        for field_index, value in enumerate((4, 4, second_id, 0, second_offset)):
            struct.pack_into("<I", data, arrays + field_index * slots * 4 + 4, value)
        data.extend(b"MORE")
        try:
            map_audit.parse_map_bytes(bytes(data))
        except map_audit.MapFormatError as exc:
            expected = "duplicate_section_id" if duplicate else "section_payload_overlap"
            assert str(exc).startswith(expected)
        else:
            raise AssertionError("invalid duplicate/overlap was accepted")


def main() -> int:
    test_u4_variants_and_supported_directory_layouts()
    test_invalid_magic_and_directory_size_are_rejected()
    test_duplicate_ids_and_overlapping_sections_are_rejected()
    print("PASS: MAP structural preflight synthetic regressions")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
