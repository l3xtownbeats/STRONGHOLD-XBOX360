#!/usr/bin/env python3
"""Host tests for the fail-closed dual-delivery source validator.

These tests use ordinary text fixtures only. They never construct game assets,
never invoke a bake step, and never publish or package a game.
"""
from __future__ import annotations

import hashlib
import importlib.util
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "release" / "build_dual_delivery.py"
SPEC = importlib.util.spec_from_file_location("build_dual_delivery", SCRIPT)
assert SPEC is not None and SPEC.loader is not None
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class ManifestTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory(prefix="stronghold-dual-delivery-")
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        (self.root / "data").mkdir()
        (self.root / "data" / "readme.txt").write_text("ordinary test fixture\n", encoding="utf-8")
        (self.root / "reference.txt").write_text("metadata fixture\n", encoding="utf-8")
        self.manifest = self.root / "SHA256SUMS.txt"
        rows = []
        for path in sorted(p for p in self.root.rglob("*") if p.is_file() and p != self.manifest):
            rows.append(f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.relative_to(self.root).as_posix()}")
        self.manifest.write_text("\n".join(rows) + "\n", encoding="utf-8")
        self.manifest_sha = hashlib.sha256(self.manifest.read_bytes()).hexdigest()

    def test_title_id_is_loaded_from_cmake_single_source_of_truth(self) -> None:
        self.assertEqual(MODULE.read_project_title_id(), 0x53545250)

    def test_complete_original_resource_inventory_is_explicit(self) -> None:
        self.assertIn("help", MODULE.REQUIRED_DIRS)
        self.assertTrue({"delete.ani", "hand.ani", "jester.ani", "sword.ani"} <= set(MODULE.REQUIRED_FILES))
        self.assertTrue({".map", ".gm1", ".tgx", ".bik", ".wav"} <= set(MODULE.MIN_COUNTS))

    def test_hash_manifest_accepts_exact_hashes_and_returns_relative_names(self) -> None:
        rows = MODULE.parse_sha256_manifest(self.root, self.manifest, self.manifest_sha)
        self.assertEqual(set(rows), {"data/readme.txt", "reference.txt"})

    def test_builder_rejects_symlinked_asset_root(self) -> None:
        link = self.root.parent / (self.root.name + "-link")
        try:
            link.symlink_to(self.root, target_is_directory=True)
        except (OSError, NotImplementedError):
            self.skipTest("directory symlinks are unavailable on this host")
        self.addCleanup(lambda: link.unlink(missing_ok=True))
        args = type("Args", (), {
            "asset_root": link,
            "source_manifest": "SHA256SUMS.txt",
            "source_manifest_sha256": self.manifest_sha,
            "output_dir": self.root.parent / (self.root.name + "-out"),
            "xex": self.root / "no-xex",
            "timeout": 1,
            "source_label": "test fixture",
            "source_provenance": "unit test",
        })()
        with self.assertRaisesRegex(MODULE.DeliveryError, "asset root must not be a symlink"):
            MODULE.build(args)

    def test_hash_manifest_rejects_wrong_pinned_manifest_hash(self) -> None:
        with self.assertRaisesRegex(MODULE.DeliveryError, "manifest SHA-256 mismatch"):
            MODULE.parse_sha256_manifest(self.root, self.manifest, "0" * 64)

    def test_hash_manifest_rejects_traversal(self) -> None:
        escaped = self.root / "escape.txt"
        escaped.write_text("outside\n", encoding="utf-8")
        self.manifest.write_text(
            f"{hashlib.sha256(escaped.read_bytes()).hexdigest()}  ../escape.txt\n",
            encoding="utf-8",
        )
        with self.assertRaisesRegex(MODULE.DeliveryError, "unsafe source manifest path"):
            MODULE.parse_sha256_manifest(
                self.root, self.manifest, hashlib.sha256(self.manifest.read_bytes()).hexdigest()
            )

    def test_hash_manifest_rejects_payload_mismatch(self) -> None:
        (self.root / "data" / "readme.txt").write_text("changed after manifest\n", encoding="utf-8")
        with self.assertRaisesRegex(MODULE.DeliveryError, "source asset SHA-256 mismatch"):
            MODULE.parse_sha256_manifest(self.root, self.manifest, self.manifest_sha)

    def test_original_content_validator_fails_closed_on_partial_source(self) -> None:
        rows = MODULE.parse_sha256_manifest(self.root, self.manifest, self.manifest_sha)
        with self.assertRaisesRegex(MODULE.DeliveryError, "required original resource"):
            MODULE.validate_original_data(self.root / "data", rows)

    def test_fat32_payload_accepts_normal_files(self) -> None:
        payload = self.root / "payload"
        payload.mkdir()
        (payload / "small.bin").write_bytes(b"small")
        result = MODULE.validate_fat32_payload(payload)
        self.assertEqual(result["files"], 1)
        self.assertEqual(result["max_file_bytes"], 5)

    def test_fat32_payload_rejects_oversized_file(self) -> None:
        payload = self.root / "payload"
        payload.mkdir()
        with (payload / "too-large.bin").open("wb") as stream:
            stream.truncate(0x100000000)
        with self.assertRaisesRegex(MODULE.DeliveryError, "FAT32 single-file limit exceeded"):
            MODULE.validate_fat32_payload(payload)

    def test_god_package_passes_title_id_root_to_xverter(self) -> None:
        source = SCRIPT.read_text(encoding="utf-8")
        self.assertIn("god_title_root", source)
        self.assertIn('f"{TITLE_ID:08X}"', source)
        self.assertIn('god_format.parse_header(str(header_path))', source)

    def test_flash_content_path_constants(self) -> None:
        self.assertEqual(MODULE.TITLE_ID, 0x53545250)
        self.assertEqual(MODULE.GOD_CONTENT_TYPE, 0x00007000)

    def test_manifest_verification_does_not_modify_source_tree(self) -> None:
        before = {
            p.relative_to(self.root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in self.root.rglob("*") if p.is_file()
        }
        MODULE.parse_sha256_manifest(self.root, self.manifest, self.manifest_sha)
        after = {
            p.relative_to(self.root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in self.root.rglob("*") if p.is_file()
        }
        self.assertEqual(before, after)


if __name__ == "__main__":
    unittest.main(verbosity=2)
