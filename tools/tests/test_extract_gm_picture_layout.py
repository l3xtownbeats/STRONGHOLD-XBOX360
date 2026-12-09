#!/usr/bin/env python3
import importlib.util
import struct
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).with_name("extract_gm_picture_layout.py")
spec = importlib.util.spec_from_file_location("gm_layout", SCRIPT)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class LayoutScannerTest(unittest.TestCase):
    def test_recovers_stronghold_80_byte_registry_and_picture_offsets(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            gm = root / "gm"
            gm.mkdir()
            for name, count in (
                ("tile_land8", 512),
                ("tile_chevrons", 512),
                ("tile_sea8", 1060),
                ("tree_chestnut", 148),
                ("font_stronghold", 477),
            ):
                raw = bytearray(64)
                struct.pack_into("<I", raw, 12, count)
                (gm / f"{name}.gm1").write_bytes(raw)

            exe = bytearray(8192)
            names = ("tile_null", "tile_land8", "tile_null", "tile_chevrons", "Tree_Chestnut", "tile_sea8", "null")
            base = 344  # 24 modulo 80, matching the Stronghold 1 registry alignment.
            for i, name in enumerate(names):
                entry = name.encode("ascii") + b"\0"
                exe[base + i * 80:base + i * 80 + len(entry)] = entry

            # A decoy filename occurrence on a different alignment must not win.
            decoy = b"tile_land8\0"
            exe[701:701 + len(decoy)] = decoy
            exe_path = root / "Stronghold.exe"
            exe_path.write_bytes(exe)

            report = module.extract_layout(exe_path, gm)
            self.assertEqual(report["status"], "PASS")
            self.assertEqual(report["table_stride"], 80)
            self.assertEqual(report["table_residue"], 24)
            self.assertEqual(report["table_start_file_offset"], base)
            self.assertEqual(report["slot_count_recovered"], 7)
            self.assertEqual(report["registered_gm1_file_count"], 4)
            self.assertEqual(report["placeholder_slot_count"], 3)
            self.assertEqual(report["unregistered_gm1_files"], ["font_stronghold"])
            self.assertEqual([x["name"] for x in report["slots"]], list(names))
            self.assertEqual([x["first_picture"] for x in report["slots"]], [0, 0, 512, 512, 1024, 1172, 2232])
            self.assertEqual(report["total_registered_pictures"], 2232)
            self.assertEqual(report["missing_non_placeholder_gm1"], [])
            self.assertTrue(report["complete"])


if __name__ == "__main__":
    unittest.main()
