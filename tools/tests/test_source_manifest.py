#!/usr/bin/env python3
"""Host tests for the local original-source SHA256 manifest generator."""
from __future__ import annotations

import hashlib
import importlib.util
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "tools/release/create_source_manifest.py"
SPEC = importlib.util.spec_from_file_location("create_source_manifest", SCRIPT)
assert SPEC is not None and SPEC.loader is not None
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class SourceManifestTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory(prefix="stronghold-source-manifest-")
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        (self.root / "data" / "gm").mkdir(parents=True)
        (self.root / "data" / "maps").mkdir(parents=True)
        (self.root / "data" / "gm" / "land.gm1").write_bytes(b"fixture gm1 bytes")
        (self.root / "data" / "maps" / "mission1.map").write_bytes(b"fixture map bytes")

    def test_creates_sorted_relative_sha256_manifest(self) -> None:
        output = self.root / "SHA256SUMS.txt"
        before = {
            path.relative_to(self.root).as_posix(): hashlib.sha256(path.read_bytes()).hexdigest()
            for path in (self.root / "data").rglob("*") if path.is_file()
        }
        digest = MODULE.create_manifest(self.root, output, jobs=4)
        after = {
            path.relative_to(self.root).as_posix(): hashlib.sha256(path.read_bytes()).hexdigest()
            for path in (self.root / "data").rglob("*") if path.is_file()
        }
        self.assertEqual(before, after)
        self.assertEqual(digest, hashlib.sha256(output.read_bytes()).hexdigest())
        rows = output.read_text(encoding="utf-8").splitlines()
        self.assertEqual([row.split(None, 1)[1] for row in rows], [
            "data/gm/land.gm1", "data/maps/mission1.map"
        ])
        self.assertTrue(all(len(row.split(None, 1)[0]) == 64 for row in rows))

    def test_manifest_paths_are_sorted_deterministically_casefold_then_exact(self) -> None:
        (self.root / "data" / "gm" / "Land.gm1").write_bytes(b"upper")
        (self.root / "data" / "gm" / "land.gm1").write_bytes(b"lower")
        output = self.root / "SHA256SUMS.txt"
        MODULE.create_manifest(self.root, output, jobs=3)
        paths = [line.split(None, 1)[1] for line in output.read_text(encoding="utf-8").splitlines()]
        self.assertEqual(paths, [
            "data/gm/Land.gm1",
            "data/gm/land.gm1",
            "data/maps/mission1.map",
        ][:len(paths)])

    def test_refuses_to_overwrite_an_existing_manifest(self) -> None:
        output = self.root / "SHA256SUMS.txt"
        output.write_text("owner manifest\n", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "refusing overwrite"):
            MODULE.create_manifest(self.root, output, jobs=1)
        self.assertEqual(output.read_text(encoding="utf-8"), "owner manifest\n")

    def test_rejects_empty_data_root(self) -> None:
        root = self.root / "empty-root"
        (root / "data").mkdir(parents=True)
        with self.assertRaisesRegex(ValueError, "no regular files"):
            MODULE.create_manifest(root, root / "SHA256SUMS.txt", jobs=1)

    def test_rejects_manifest_inside_data(self) -> None:
        output = self.root / "data" / "SHA256SUMS.txt"
        with self.assertRaisesRegex(ValueError, "outside data"):
            MODULE.create_manifest(self.root, output, jobs=1)

    def test_rejects_symlinked_source_files(self) -> None:
        target = self.root / "external.bin"
        target.write_bytes(b"outside")
        link = self.root / "data" / "gm" / "external.bin"
        try:
            link.symlink_to(target)
        except (OSError, NotImplementedError):
            self.skipTest("symlinks are unavailable on this host")
        with self.assertRaisesRegex(ValueError, "symlinked directory|non-regular source file"):
            MODULE.create_manifest(self.root, self.root / "SHA256SUMS.txt", jobs=2)


if __name__ == "__main__":
    unittest.main(verbosity=2)
