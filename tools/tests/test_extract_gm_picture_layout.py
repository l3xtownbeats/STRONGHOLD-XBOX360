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
    def test_recovers_order_and_cumulative_picture_ids(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            gm = root / "gm"
            gm.mkdir()
            for name, count in (("tile_land8", 512), ("tile_chevrons", 512), ("tile_sea8", 1060), ("tree_oak", 148)):
                raw = bytearray(64)
                struct.pack_into("<I", raw, 12, count)
                (gm / f"{name}.gm1").write_bytes(raw)
            exe = bytearray(12000)
            names = ("tile_null", "tile_land8", "tile_chevrons", "tile_null", "tile_sea8", "tree_oak")
            base = 4096
            for i, name in enumerate(names):
                exe[base + i * 1000:base + i * 1000 + len(name)] = name.encode("ascii")
            exe_path = root / "Stronghold.exe"
            exe_path.write_bytes(exe)
            report = module.extract_layout(exe_path, gm)
            self.assertEqual(report["status"], "PASS")
            self.assertEqual(report["slot_count_recovered"], 6)
            self.assertEqual([x["name"] for x in report["slots"]], list(names))
            self.assertEqual([x["first_picture"] for x in report["slots"]], [0, 0, 512, 1024, 1024, 2084])
            self.assertEqual(report["total_registered_pictures"], 2232)
            self.assertTrue(report["complete"])

if __name__ == "__main__":
    unittest.main()
