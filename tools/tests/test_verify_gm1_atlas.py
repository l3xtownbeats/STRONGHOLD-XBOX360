#!/usr/bin/env python3
from __future__ import annotations

import hashlib
import json
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "gm1-reference"))
from verify_gm1_atlas import verify


class VerifyGm1AtlasTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.group_dir = self.root / "groups"
        self.group_dir.mkdir()
        self.manifest_path = self.root / "manifest.json"
        self.atlas_path = self.root / "atlas.png"
        self.tiles = [
            (0, 0, 0, 1, 2, bytes([255, 0, 0, 255, 0, 255, 0, 255])),
            (1, 2, 0, 1, 2, bytes([0, 0, 255, 255, 255, 255, 0, 255])),
        ]
        image = Image.new("RGBA", (3, 2), (0, 0, 0, 0))
        entries = []
        for group, x, y, width, height, raw in self.tiles:
            (self.group_dir / f"c_group_{group:04d}.rgba").write_bytes(raw)
            image.paste(Image.frombytes("RGBA", (width, height), raw), (x, y))
            entries.append({
                "group": group, "x": x, "y": y,
                "width": width, "height": height,
                "source_rgba_sha256": hashlib.sha256(raw).hexdigest(),
            })
        image.save(self.atlas_path)
        self.manifest = {
            "atlas_width": 3, "atlas_height": 2, "records": 2,
            "pixels": 4, "entries": entries,
        }
        self._write_manifest()

    def tearDown(self):
        self.temp.cleanup()

    def _write_manifest(self):
        self.manifest_path.write_text(json.dumps(self.manifest), encoding="utf-8")

    def test_exact_repack_passes(self):
        result = verify(self.manifest_path, self.atlas_path, self.group_dir)
        self.assertEqual(result["groups"], 2)
        self.assertEqual(result["pixels"], 4)
        self.assertEqual(result["pixel_mismatches"], 0)

    def test_clipped_geometry_rejected(self):
        self.manifest["entries"][1]["x"] = 3
        self._write_manifest()
        with self.assertRaisesRegex(ValueError, "clipped"):
            verify(self.manifest_path, self.atlas_path, self.group_dir)

    def test_duplicate_group_rejected(self):
        self.manifest["entries"][1]["group"] = 0
        self._write_manifest()
        with self.assertRaisesRegex(ValueError, "duplicate"):
            verify(self.manifest_path, self.atlas_path, self.group_dir)

    def test_pixel_mismatch_rejected(self):
        altered = Image.open(self.atlas_path).convert("RGBA")
        altered.putpixel((0, 0), (1, 2, 3, 4))
        altered.save(self.atlas_path)
        with self.assertRaisesRegex(ValueError, "pixels differ"):
            verify(self.manifest_path, self.atlas_path, self.group_dir)

    def test_incomplete_group_set_rejected(self):
        self.manifest["entries"].pop()
        self._write_manifest()
        with self.assertRaisesRegex(ValueError, "entry count"):
            verify(self.manifest_path, self.atlas_path, self.group_dir)


if __name__ == "__main__":
    unittest.main()
