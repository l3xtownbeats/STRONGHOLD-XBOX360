from __future__ import annotations

import hashlib
import importlib.util
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]


def load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec is not None and spec.loader is not None
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


STAGER = load_module("stage_hd_full_game_data", ROOT / "tools/release/stage_hd_full_game_data.py")
VERIFIER = load_module("verify_hd_game_data_manifest", ROOT / "tools/release/verify_hd_game_data_manifest.py")


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def make_source(root: Path, exe: bytes) -> None:
    root.mkdir(parents=True)
    (root / "Stronghold.exe").write_bytes(exe)
    (root / "sh.tex").write_bytes(b"original-tex-data")
    (root / "stronghold.mlb").write_bytes(b"original-mlb-data")
    for directory in ("gm", "gfx", "gfx8", "maps", "help", "fx", "binks"):
        (root / directory).mkdir()
    (root / "gm" / "tile_land8.gm1").write_bytes(b"gm1-original")
    (root / "gfx" / "interface.tgx").write_bytes(b"tgx-original")
    (root / "maps" / "mission1.map").write_bytes(b"map-original")
    (root / "help" / "readme.txt").write_bytes(b"help-original")
    (root / "fx" / "music.raw").write_bytes(b"music-original")
    (root / "binks" / "intro.bik").write_bytes(b"video-original")
    (root / "binkw32.dll").write_bytes(b"windows-dll")
    (root / "map-editor.exe").write_bytes(b"windows-exe")


def write_manifest(data_root: Path, result: dict, exe: bytes) -> Path:
    manifest = {
        "schema": "stronghold_hd_full_game_data_manifest_v1",
        "source_edition": "Stronghold HD 1.11",
        "source_executable": {
            "bytes": len(exe), "sha256": digest(exe), "staged_as": "Stronghold.exe.bin"
        },
        "staging_policy": "byte-identical",
        "required_core_directories": list(STAGER.CORE_DIRS),
        "required_core_files": list(STAGER.CORE_FILES),
        "summary": {"files": result["files"], "bytes": result["bytes"],
                    "extension_counts": result["extensions"]},
        "excluded_windows_binaries": result["excluded"],
        "assets": result["assets"],
    }
    path = data_root / "HD_GAME_DATA_SHA256.json"
    path.write_text(json.dumps(manifest), encoding="utf-8")
    return path


class FullHdGameDataStageTests(unittest.TestCase):
    def test_stages_all_original_resource_families_byte_identically(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "source"
            destination = root / "Aurora" / "GameData"
            exe = b"fixture-hd-exe"
            make_source(source, exe)
            with patch.object(STAGER, "HD_EXE_BYTES", len(exe)), \
                 patch.object(STAGER, "HD_EXE_SHA256", digest(exe)):
                result = STAGER.stage(source, destination)
            self.assertEqual((destination / "Stronghold.exe.bin").read_bytes(), exe)
            self.assertEqual((destination / "maps" / "mission1.map").read_bytes(), b"map-original")
            self.assertEqual((destination / "gm" / "tile_land8.gm1").read_bytes(), b"gm1-original")
            self.assertEqual((destination / "gfx" / "interface.tgx").read_bytes(), b"tgx-original")
            self.assertEqual((destination / "fx" / "music.raw").read_bytes(), b"music-original")
            self.assertEqual((destination / "binks" / "intro.bik").read_bytes(), b"video-original")
            self.assertFalse((destination / "binkw32.dll").exists())
            self.assertFalse((destination / "map-editor.exe").exists())
            self.assertIn("binkw32.dll", result["excluded"])
            self.assertIn("map-editor.exe", result["excluded"])
            manifest = write_manifest(destination, result, exe)
            with patch.object(VERIFIER, "HD_EXE_BYTES", len(exe)), \
                 patch.object(VERIFIER, "HD_EXE_SHA256", digest(exe)):
                checked = VERIFIER.verify(destination, manifest)
            self.assertEqual(checked["files"], result["files"])
            self.assertGreater(checked["bytes"], len(exe))

    def test_refuses_different_existing_file(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "source"
            destination = root / "GameData"
            exe = b"fixture-hd-exe"
            make_source(source, exe)
            destination.mkdir()
            (destination / "sh.tex").write_bytes(b"not-original")
            with patch.object(STAGER, "HD_EXE_BYTES", len(exe)), \
                 patch.object(STAGER, "HD_EXE_SHA256", digest(exe)):
                with self.assertRaisesRegex(ValueError, "refusing to overwrite"):
                    STAGER.stage(source, destination)

    def test_rejects_wrong_original_executable_identity(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "source"
            make_source(source, b"not-the-pinned-pe")
            with patch.object(STAGER, "HD_EXE_BYTES", 999), \
                 patch.object(STAGER, "HD_EXE_SHA256", "0" * 64):
                with self.assertRaisesRegex(ValueError, "does not match pinned"):
                    STAGER.stage(source, root / "GameData")

    def test_manifest_detects_resource_tampering(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "source"
            destination = root / "GameData"
            exe = b"fixture-hd-exe"
            make_source(source, exe)
            with patch.object(STAGER, "HD_EXE_BYTES", len(exe)), \
                 patch.object(STAGER, "HD_EXE_SHA256", digest(exe)):
                result = STAGER.stage(source, destination)
            manifest = write_manifest(destination, result, exe)
            (destination / "maps" / "mission1.map").write_bytes(b"MAP-ORIGINAL")
            with patch.object(VERIFIER, "HD_EXE_BYTES", len(exe)), \
                 patch.object(VERIFIER, "HD_EXE_SHA256", digest(exe)):
                with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
                    VERIFIER.verify(destination, manifest)

    def test_preserves_legitimate_empty_source_files(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "source"
            destination = root / "GameData"
            exe = b"fixture-hd-exe"
            make_source(source, exe)
            (source / "fx" / "empty.raw").write_bytes(b"")
            with patch.object(STAGER, "HD_EXE_BYTES", len(exe)), \
                 patch.object(STAGER, "HD_EXE_SHA256", digest(exe)):
                result = STAGER.stage(source, destination)
            empty = destination / "fx" / "empty.raw"
            self.assertTrue(empty.is_file())
            self.assertEqual(empty.read_bytes(), b"")
            manifest = write_manifest(destination, result, exe)
            with patch.object(VERIFIER, "HD_EXE_BYTES", len(exe)), \
                 patch.object(VERIFIER, "HD_EXE_SHA256", digest(exe)):
                self.assertEqual(VERIFIER.verify(destination, manifest)["files"], result["files"])

    def test_dry_run_does_not_write_game_data(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "source"
            destination = root / "not-created"
            exe = b"fixture-hd-exe"
            make_source(source, exe)
            with patch.object(STAGER, "HD_EXE_BYTES", len(exe)), \
                 patch.object(STAGER, "HD_EXE_SHA256", digest(exe)):
                result = STAGER.stage(source, destination, dry_run=True)
            self.assertGreater(result["files"], 0)
            self.assertFalse(destination.exists())


if __name__ == "__main__":
    unittest.main(verbosity=2)
