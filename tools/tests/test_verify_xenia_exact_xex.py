#!/usr/bin/env python3
"""Regression tests for exact GATE-A XEX identity and Xenia entry evidence."""
from __future__ import annotations

import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
VERIFIER = ROOT / "tools/release/verify_xenia_exact_xex.py"
SOURCE_HEAD = "a" * 40
XENIA_REVISION = "60622f4"
TITLE_START = "STRONGHOLD INFO operation=TITLE_START status=0x00000000\\n"


class ExactXexVerifierTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.xex = self.root / "StrongholdHD.xex"
        self.log = self.root / "StrongholdXbox360.log"
        self.hash_log = self.root / "xex2-hash.log"
        self.output = self.root / "xenia-exact.json"
        self.xex_bytes = b"XEX2" + bytes(range(64))
        self.xex.write_bytes(self.xex_bytes)
        self.log.write_text(TITLE_START, encoding="utf-8")
        self.write_hash_log()

    def tearDown(self) -> None:
        self.temp.cleanup()

    def write_hash_log(self, *, size: int | None = None, sha256: str | None = None) -> None:
        self.hash_log.write_text(
            "StrongholdHD.xex: "
            f"{len(self.xex_bytes) if size is None else size} bytes "
            f"SHA256={sha256 or hashlib.sha256(self.xex_bytes).hexdigest()}\\n",
            encoding="utf-8",
        )

    def invoke(self, *, exit_status: int = 124, xex: Path | None = None,
               source_head: str = SOURCE_HEAD) -> subprocess.CompletedProcess[str]:
        return subprocess.run(
            [sys.executable, str(VERIFIER), "--log", str(self.log),
             "--xex", str(xex or self.xex), "--build-hash-log", str(self.hash_log),
             "--source-head", source_head, "--xenia-revision", XENIA_REVISION,
             "--exit-status", str(exit_status), "--output", str(self.output)],
            check=False, capture_output=True, text=True,
        )

    def test_accepts_exact_artifact_and_title_start(self) -> None:
        result = self.invoke()
        self.assertEqual(result.returncode, 0, result.stderr)
        report = json.loads(self.output.read_text(encoding="utf-8"))
        self.assertEqual(report["schema"], "stronghold-xenia-exact-xex-v1")
        self.assertEqual(report["source_head"], SOURCE_HEAD)
        self.assertEqual(report["xex_name"], "StrongholdHD.xex")
        self.assertEqual(report["xex_magic"], "XEX2")
        self.assertEqual(report["xex_bytes"], len(self.xex_bytes))
        self.assertEqual(report["xex_sha256"], hashlib.sha256(self.xex_bytes).hexdigest())
        self.assertTrue(report["gate_a_hash_log_match"])
        self.assertTrue(report["title_start_marker"])
        self.assertFalse(report["gameplay_claim"])
        self.assertTrue(report["accepted"])

    def test_rejects_missing_title_start(self) -> None:
        self.log.write_text("Xenia loaded executable\\n", encoding="utf-8")
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("TITLE_START", result.stderr)

    def test_rejects_gate_a_hash_mismatch(self) -> None:
        self.write_hash_log(sha256="0" * 64)
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("does not match", result.stderr)

    def test_rejects_non_xex2_magic(self) -> None:
        self.xex.write_bytes(b"NOPE" + bytes(range(64)))
        self.write_hash_log()
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("XEX2 magic", result.stderr)

    def test_rejects_wrong_xex_filename(self) -> None:
        wrong = self.root / "StrongholdXeniaProfile.xex"
        self.xex.rename(wrong)
        result = self.invoke(xex=wrong)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("must run StrongholdHD.xex", result.stderr)

    def test_rejects_unexpected_xenia_exit_status(self) -> None:
        result = self.invoke(exit_status=139)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("status 139", result.stderr)

    def test_rejects_bad_source_commit(self) -> None:
        result = self.invoke(source_head="not-a-commit")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("full 40-character", result.stderr)


if __name__ == "__main__":
    unittest.main(verbosity=2)
