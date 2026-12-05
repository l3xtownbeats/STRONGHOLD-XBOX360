#!/usr/bin/env python3
"""Unit tests for the pinned original Stronghold map-editor PE extractor."""
from __future__ import annotations

import struct
import unittest

from tools.research.extract_map_editor_catalog import extract_catalog, parse_pe_sections


def make_pe32() -> bytes:
    image = bytearray(0x500)
    image[0:2] = b"MZ"
    struct.pack_into("<I", image, 0x3C, 0x80)
    image[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", image, 0x84, 0x14C, 2, 0, 0, 0, 0xE0, 0x0102)
    optional = 0x98
    struct.pack_into("<H", image, optional, 0x10B)
    struct.pack_into("<I", image, optional + 28, 0x400000)
    table = optional + 0xE0

    def section(at: int, name: bytes, va: int, raw_size: int, raw_offset: int):
        image[at:at + 8] = name.ljust(8, b"\0")
        struct.pack_into("<IIII", image, at + 8, raw_size, va, raw_size, raw_offset)
        struct.pack_into("<I", image, at + 36, 0x40000040)

    section(table, b".rdata", 0x2000, 0x100, 0x200)
    section(table + 40, b".data", 0x3000, 0x100, 0x300)

    labels = [b"UC_MAP_LANDTYPE\0", b"UC_MAP_HEIGHT\0"]
    offsets = [0x200, 0x220]
    for label, offset in zip(labels, offsets):
        image[offset:offset + len(label)] = label
    data_at = 0x300
    for i, offset in enumerate(offsets):
        slot = data_at + i * 16
        struct.pack_into("<3I", image, slot, 0x10 + i, 0x20 + i, 0x30 + i)
        string_va = 0x400000 + 0x2000 + (offset - 0x200)
        struct.pack_into("<I", image, slot + 12, string_va)
    return bytes(image)


class OriginalMapEditorCatalogTests(unittest.TestCase):
    def test_extracts_labels_and_preserves_opaque_words(self):
        report = extract_catalog(make_pe32())
        self.assertEqual(report["record_count"], 2)
        self.assertEqual(
            [row["name"] for row in report["records"]],
            ["UC_MAP_LANDTYPE", "UC_MAP_HEIGHT"],
        )
        self.assertEqual(
            report["records"][0]["opaque_preceding_u32"],
            ["0x00000010", "0x00000020", "0x00000030"],
        )
        self.assertEqual(
            report["records"][1]["opaque_preceding_u32"],
            ["0x00000011", "0x00000021", "0x00000031"],
        )
        self.assertEqual(
            report["interpretation"]["map_section_mapping"],
            "NOT ESTABLISHED",
        )

    def test_rejects_non_pe_input(self):
        with self.assertRaisesRegex(ValueError, "not a DOS/PE image"):
            parse_pe_sections(b"not-pe")

    def test_rejects_missing_section(self):
        image = bytearray(make_pe32())
        # Keep the second section header but rename it so .data is absent.
        image[0x1A0:0x1A8] = b".pdata\0\0"
        with self.assertRaisesRegex(ValueError, "missing .data"):
            extract_catalog(bytes(image))


if __name__ == "__main__":
    unittest.main()
