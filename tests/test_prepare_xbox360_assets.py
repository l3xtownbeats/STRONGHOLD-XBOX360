#!/usr/bin/env python3
import importlib.util
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "tools" / "prepare_xbox360_assets.py"
SPEC = importlib.util.spec_from_file_location("asset_stager", SCRIPT)
STAGER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(STAGER)


class AssetStagingTests(unittest.TestCase):
    def test_classification_is_conservative(self):
        self.assertEqual(STAGER.classify(Path("maps/castle.map")),
                         "COPY_ORIGINAL_MAP_PARSER_PREVIEW_ONLY")
        self.assertEqual(STAGER.classify(Path("stronghold.mlb")),
                         "COPY_ORIGINAL_RUNTIME_PROBE_ONLY")
        self.assertEqual(STAGER.classify(Path("gm/tile.gm1")),
                         "COPY_ORIGINAL_HOST_BAKE_INPUT_RUNTIME_ADAPTER_PENDING")
        self.assertEqual(STAGER.classify(Path("binks/intro.bik")),
                         "COPY_ORIGINAL_VIDEO_ADAPTER_PENDING")
        self.assertEqual(STAGER.classify(Path("unknown.bin")),
                         "COPY_ORIGINAL_FORMAT_REVIEW_REQUIRED")

    def test_copy_preserves_bytes_paths_and_manifest_hashes(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "App_Executables"
            (source / "maps").mkdir(parents=True)
            (source / "gm").mkdir()
            (source / "maps" / "mission.map").write_bytes(b"MAP\\x00\\xff")
            (source / "gm" / "tile.gm1").write_bytes(bytes(range(256)))
            destination = root / "out" / "data"
            manifest = root / "out" / "ASSET_MANIFEST.json"
            run = subprocess.run(
                [sys.executable, str(SCRIPT), str(source), str(destination),
                 "--manifest", str(manifest)],
                check=False, capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stderr)
            self.assertEqual((destination / "maps" / "mission.map").read_bytes(),
                             (source / "maps" / "mission.map").read_bytes())
            self.assertEqual((destination / "gm" / "tile.gm1").read_bytes(),
                             (source / "gm" / "tile.gm1").read_bytes())
            data = json.loads(manifest.read_text(encoding="utf-8"))
            self.assertEqual(data["file_count"], 2)
            self.assertTrue(all(item["byte_identical"] for item in data["files"]))
            self.assertEqual(data["copied"], 2)

            # A second pass must be idempotent and avoid rewriting identical files.
            second = subprocess.run(
                [sys.executable, str(SCRIPT), str(source), str(destination),
                 "--manifest", str(manifest)],
                check=False, capture_output=True, text=True)
            self.assertEqual(second.returncode, 0, second.stderr)
            data = json.loads(manifest.read_text(encoding="utf-8"))
            self.assertEqual(data["copied"], 0)
            self.assertEqual(data["already_identical"], 2)

    def test_empty_source_is_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "empty"
            source.mkdir()
            result = subprocess.run(
                [sys.executable, str(SCRIPT), str(source), str(root / "out")],
                check=False, capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)


if __name__ == "__main__":
    unittest.main()
