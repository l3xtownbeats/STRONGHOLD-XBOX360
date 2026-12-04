#!/usr/bin/env python3
import importlib.util
import struct
import sys
import unittest
import zlib
from pathlib import Path

SCRIPT = Path("tools/bake/gm1_frontend_buttons_to_shbe.py").resolve()
spec = importlib.util.spec_from_file_location("gm1_frontend_buttons_to_shbe", SCRIPT)
module = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = module
assert spec.loader is not None
spec.loader.exec_module(module)


class RleTests(unittest.TestCase):
    def test_literal_newline_and_rgb555(self):
        encoded = bytes([0x01, 0x00, 0x7C, 0xE0, 0x03, 0x80,
                         0x01, 0x1F, 0x00, 0xFF, 0x7F])
        rgba, stats = module.decode_rle(encoded, 2, 2)
        self.assertEqual(rgba, bytes((248,0,0,255, 0,248,0,255,
                                      0,0,248,255, 248,248,248,255)))
        self.assertEqual(stats["newline_tokens"], 1)
        self.assertEqual(stats["literal_pixels_written"], 4)

    def test_transparency_repeat_and_legacy_unknown(self):
        encoded = bytes([0x20, 0x41, 0x00, 0x7C, 0x60, 0xE0, 0x03])
        rgba, stats = module.decode_rle(encoded, 4, 1)
        self.assertEqual(rgba, bytes((0,0,0,0, 248,0,0,255,
                                      248,0,0,255, 0,248,0,255)))
        self.assertEqual(stats["literal_pixels_written"], 3)

    def test_truncated_literal_fails(self):
        with self.assertRaisesRegex(ValueError, "truncated RGB1555"):
            module.decode_rle(bytes([0x00, 0x12]), 1, 1)

    def test_invalid_dimensions_fail(self):
        with self.assertRaisesRegex(ValueError, "invalid TGX RLE dimensions"):
            module.decode_rle(b"", 0, 1)


class Gm1Tests(unittest.TestCase):
    def fixture(self):
        fixed = bytearray(88)
        struct.pack_into("<I", fixed, 12, 1)
        struct.pack_into("<I", fixed, 20, 1)
        payload = bytes([0x00, 0x00, 0x7C])
        header = struct.pack("<HHHHBBHBBBB", 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0)
        return bytes(fixed) + bytes(5120) + struct.pack("<I",0) + struct.pack("<I",len(payload)) + header + payload

    def test_valid_tables(self):
        raw = self.fixture()
        rows = module.parse_gm1(raw, 1, 1)
        self.assertEqual(rows[0]["width"], 1)
        self.assertEqual(rows[0]["size"], 3)
        self.assertEqual(raw[rows[0]["offset"]:rows[0]["offset"]+3], bytes([0,0,0x7c]))

    def test_wrong_identity_and_bounds_rejected(self):
        raw = self.fixture()
        with self.assertRaisesRegex(ValueError, "identity mismatch"):
            module.parse_gm1(raw, 6, 1)
        damaged = bytearray(raw)
        struct.pack_into("<I", damaged, 88 + 5120, 100)
        with self.assertRaisesRegex(ValueError, "out of bounds"):
            module.parse_gm1(bytes(damaged), 1, 1)


class ShbeTests(unittest.TestCase):
    def test_header_and_crc(self):
        raw, details = module.encode_shbe(bytes((255,0,0,255)), 1, 1)
        self.assertEqual(raw[:4], b"SHBE")
        self.assertEqual(struct.unpack_from(">HHII", raw, 4),
                         (1, 2, 1, zlib.crc32(raw[16:]) & 0xffffffff))
        self.assertEqual((details["width"], details["height"], details["bytes"]), (1,1,28))


if __name__ == "__main__":
    unittest.main(verbosity=2)
