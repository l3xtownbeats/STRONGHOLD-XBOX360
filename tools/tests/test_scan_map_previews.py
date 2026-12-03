#!/usr/bin/env python3
"""Real Sourcehold Preview codec tests for the isolated C1 MAP preview path."""
from __future__ import annotations

import importlib.util
import struct
import tempfile
import unittest
from pathlib import Path

from sourcehold.maps.Preview import Preview
from sourcehold.structure_tools.Buffer import Buffer

SCRIPT = Path(__file__).resolve().parents[1] / "research" / "scan_map_previews.py"
SPEC = importlib.util.spec_from_file_location("scan_map_previews", SCRIPT)
SCANNER = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(SCANNER)


def make_map(path: Path, *, trailing: bytes = b"not-a-valid-directory") -> bytes:
    # Sourcehold's real compressor and Preview serializer produce the exact
    # 12-byte compressed-section header + DCL payload consumed by the scanner.
    uncompressed = bytes(512) + bytes((i * 13) & 0xFF for i in range(200 * 200))
    preview = Preview()
    preview.set_data(uncompressed)
    preview.pack(force=True)
    section_buffer = Buffer()
    preview.serialize_to_buffer(section_buffer)
    section = section_buffer.getvalue()
    raw = struct.pack("<II", 0xFFFFFFFF, len(section)) + section + trailing
    path.write_bytes(raw)
    return raw


class SourceholdPreviewScanTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.map_path = self.root / "fixture.map"

    def tearDown(self):
        self.temp.cleanup()

    def test_valid_preview_passes_without_parsing_directory(self):
        raw = make_map(self.map_path)
        row = SCANNER.scan(self.map_path, "fixture/fixture.map")
        self.assertEqual(row["status"], "PASS")
        self.assertEqual(row["relative_path"], "fixture/fixture.map")
        self.assertEqual((row["width"], row["height"]), (200, 200))
        self.assertEqual(row["preview_data_offset"], 20)
        self.assertEqual(row["map_sha256"], SCANNER.sha(raw))
        self.assertEqual(row["preview_raw_bytes"], 512 + 40000)

    def test_corrupt_crc_is_rejected(self):
        make_map(self.map_path)
        raw = bytearray(self.map_path.read_bytes())
        raw[16] ^= 0x01  # CRC field inside the Sourcehold 12-byte subrecord.
        self.map_path.write_bytes(raw)
        with self.assertRaises((AssertionError, ValueError)):
            SCANNER.scan(self.map_path)

    def test_outer_preview_size_mismatch_is_rejected(self):
        make_map(self.map_path)
        raw = bytearray(self.map_path.read_bytes())
        struct.pack_into("<I", raw, 4, struct.unpack_from("<I", raw, 4)[0] + 1)
        self.map_path.write_bytes(raw)
        with self.assertRaises(ValueError):
            SCANNER.scan(self.map_path)

    def test_truncated_header_is_rejected(self):
        self.map_path.write_bytes(b"\xff\xff\xff\xff" + bytes(8))
        with self.assertRaises(ValueError):
            SCANNER.scan(self.map_path)


if __name__ == "__main__":
    unittest.main(verbosity=2)
