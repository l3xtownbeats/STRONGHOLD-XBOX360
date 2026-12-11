#!/usr/bin/env python3
from __future__ import annotations

import hashlib
import io
import sys
import importlib.util
import tempfile
import unittest
from contextlib import redirect_stdout
from unittest.mock import patch
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "release" / "stage_hd_gamedata.py"
SPEC = importlib.util.spec_from_file_location("stage_hd_gamedata", SCRIPT)
assert SPEC is not None and SPEC.loader is not None
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class StageHdGameDataTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        self.source = self.root / "App_Executables"
        self.destination = self.root / "GameData"
        for name in MODULE.REQUIRED_DIRS:
            (self.source / name).mkdir(parents=True, exist_ok=True)
        for name in MODULE.REQUIRED_FILES:
            (self.source / name).write_bytes((name + "-fixture").encode())
        self.pe = b"fixture-original-hd-pe32"
        (self.source / "Stronghold.exe").write_bytes(self.pe)
        (self.source / "gm" / "tile.gm1").write_bytes(b"gm1")
        (self.source / "gfx" / "image.tgx").write_bytes(b"tgx")
        (self.source / "gfx8" / "palette.dat").write_bytes(b"palette")
        (self.source / "maps" / "mission.map").write_bytes(b"map")
        (self.source / "help" / "help.hlp").write_bytes(b"help")
        (self.source / "Mss32.dll").write_bytes(b"pc dll")
        (self.source / "Setup.exe").write_bytes(b"pc installer")
        self.old = (
            MODULE.HD_EXE_BYTES,
            MODULE.HD_EXE_SHA256,
            MODULE.MINIMUM_COUNTS.copy(),
        )
        MODULE.HD_EXE_BYTES = len(self.pe)
        MODULE.HD_EXE_SHA256 = hashlib.sha256(self.pe).hexdigest()
        MODULE.MINIMUM_COUNTS = {"map": 1, "gm1": 1, "tgx": 1}

    def tearDown(self):
        MODULE.HD_EXE_BYTES, MODULE.HD_EXE_SHA256, MODULE.MINIMUM_COUNTS = self.old
        self.tmp.cleanup()

    def test_stages_all_core_assets_and_retains_pe32_as_data(self):
        manifest = MODULE.stage_gamedata(self.source, self.destination)
        self.assertTrue((self.destination / "Stronghold.exe.bin").is_file())
        self.assertEqual((self.destination / "Stronghold.exe.bin").read_bytes(), self.pe)
        self.assertFalse((self.destination / "Stronghold.exe").exists())
        self.assertFalse((self.destination / "Mss32.dll").exists())
        self.assertFalse((self.destination / "Setup.exe").exists())
        self.assertTrue((self.destination / "maps" / "mission.map").is_file())
        self.assertTrue((self.destination / "gm" / "tile.gm1").is_file())
        self.assertEqual(manifest["staged_extension_counts"]["map"], 1)
        self.assertEqual(manifest["staged_extension_counts"]["gm1"], 1)
        self.assertEqual(manifest["staged_extension_counts"]["tgx"], 1)
        result = MODULE.verify_gamedata_manifest(self.destination)
        self.assertEqual(result["files"], 8)
        self.assertEqual(result["maps"], 1)

    def test_stages_expanded_archive_data_subtree_with_sibling_pe32(self):
        app_root = self.root / "Stronghold HD"
        data_root = app_root / "data"
        app_root.mkdir(parents=True, exist_ok=True)
        import shutil
        shutil.copytree(self.source, data_root)
        executable = app_root / "Stronghold.exe"
        (data_root / "Stronghold.exe").rename(executable)

        manifest = MODULE.stage_gamedata(
            data_root, self.destination, executable_path=executable
        )
        self.assertTrue((self.destination / "Stronghold.exe.bin").is_file())
        self.assertEqual((self.destination / "Stronghold.exe.bin").read_bytes(), self.pe)
        self.assertTrue((self.destination / "maps" / "mission.map").is_file())
        self.assertTrue((self.destination / "gm" / "tile.gm1").is_file())
        self.assertEqual(manifest["staged_extension_counts"]["map"], 1)
        self.assertEqual(manifest["staged_extension_counts"]["gm1"], 1)
        self.assertEqual(MODULE.verify_gamedata_manifest(self.destination)["files"], 8)

    def test_preserves_zero_byte_original_placeholder_and_verifies_hash(self):
        (self.source / "multiplayer_log.txt").write_bytes(b"")
        manifest = MODULE.stage_gamedata(self.source, self.destination)
        target = self.destination / "multiplayer_log.txt"
        self.assertTrue(target.is_file())
        self.assertEqual(target.stat().st_size, 0)
        entry = next(item for item in manifest["files"] if item["path"] == "multiplayer_log.txt")
        self.assertEqual(entry["size_bytes"], 0)
        self.assertEqual(entry["sha256"], hashlib.sha256(b"").hexdigest())
        self.assertEqual(MODULE.verify_gamedata_manifest(self.destination)["files"], 9)

    def test_stage_cli_reports_verified_summary_schema(self):
        output = io.StringIO()
        with patch.object(
            sys,
            "argv",
            [
                "stage_hd_gamedata.py",
                "--source", str(self.source),
                "--destination", str(self.destination),
            ],
        ), redirect_stdout(output):
            exit_code = MODULE.main()

        self.assertEqual(exit_code, 0)
        report = output.getvalue()
        self.assertIn("HD_GAMEDATA_STAGE_PASS", report)
        self.assertIn("files=8", report)
        self.assertIn("maps=1", report)
        self.assertIn("gm1=1", report)
        self.assertIn("tgx=1", report)

    def test_verifier_rejects_tampered_original_resource(self):
        MODULE.stage_gamedata(self.source, self.destination)
        (self.destination / "maps" / "mission.map").write_bytes(b"tampered")
        with self.assertRaisesRegex(ValueError, "size mismatch|SHA-256 mismatch"):
            MODULE.verify_gamedata_manifest(self.destination)

    def test_staging_rejects_incomplete_original_map_corpus(self):
        (self.source / "maps" / "mission.map").unlink()
        # Keep the required directory non-empty so the file-count guard is exercised.
        (self.source / "maps" / "readme.txt").write_text("not a map", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, r"expected at least 1 .map"):
            MODULE.stage_gamedata(self.source, self.destination)


if __name__ == "__main__":
    unittest.main(verbosity=2)
