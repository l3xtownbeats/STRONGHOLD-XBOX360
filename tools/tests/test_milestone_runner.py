#!/usr/bin/env python3
"""Unit tests for the fail-closed final milestone evidence validator."""
from __future__ import annotations
import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
import shutil
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "release"))
import milestone_runner  # noqa: E402


class MilestoneRunnerTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.ledger = {
            "gates": {gate: {"status": "closed", "run_id": 1000 + i}
                      for i, gate in enumerate(milestone_runner.REQUIRED_GATES)},
            "milestones": {"M-GOD": {"status": "pending", "run_id": None}},
        }
        self.path = self.root / "evidence/final-milestone.json"
        self.path.parent.mkdir(parents=True)
        self.manifest = self.make_manifest()
        self.path.write_text(json.dumps(self.manifest), encoding="utf-8")

    def tearDown(self):
        self.temp.cleanup()

    def file_ref(self, rel, content):
        path = self.root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)
        return {"path": rel, "sha256": hashlib.sha256(content).hexdigest()}

    def make_manifest(self):
        gates = {}
        for gate in milestone_runner.REQUIRED_GATES:
            gates[gate] = {
                "run_id": self.ledger["gates"][gate]["run_id"],
                "report": self.file_ref(f"evidence/gates/{gate}.json", gate.encode()),
            }
        console_files = [
            self.file_ref("evidence/console/uart.log", b"UART evidence"),
            self.file_ref("evidence/console/first-frame.png", b"screenshot evidence"),
        ]
        artifacts = [
            self.file_ref("release/StrongholdHD.xex", b"XEX2 single XEX payload"),
            self.file_ref("release/StrongholdHD-XEX2-FreeBoot.zip", b"zip payload"),
        ]
        return {
            "schema_version": 1, "commit": "a" * 40, "gate_evidence": gates,
            "systems": {system: "PASS" for system in milestone_runner.REQUIRED_SYSTEMS},
            "terrain_mapping": {"status": "PASS", "paired_map_edits": 3,
                "distinct_visible_outcomes": 2, "held_out_pairs": 1, "offline_render_comparisons": 1},
            "gm1": {"status": "PASS", "entries": 512, "compared_pixels": 258240, "mismatches": 0},
            "fuzz": {"status": "PASS", "cases": 10000, "asan": "PASS", "ubsan": "PASS"},
            "console": {"status": "PASS", "console_model": "Xbox 360 S", "kernel_build": "17559",
                "dashboard_build": "17559", "mod_type": "RGH", "hello_xenos": "PASS",
                "freeboot_path": "PASS", "aurora": "PASS", "xexmenu": "PASS",
                "dashlaunch_default": "PASS", "controller": "PASS", "exit_to_dashboard": "PASS",
                "tested_resolutions": ["720p", "1080p"], "soak_hours": 8, "soak_errors": 0,
                "crashes": 0, "evidence_files": console_files},
            "artifacts": artifacts, "release": {"xex_count": 1, "primary_xex": "StrongholdHD.xex", "format": "F-1-XEX2"},
        }

    def test_complete_manifest_passes(self):
        self.assertEqual(milestone_runner.validate_manifest(self.root, self.path, self.ledger, "a" * 40), [])

    def test_hash_mismatch_blocks(self):
        self.manifest["console"]["evidence_files"][0]["sha256"] = "0" * 64
        self.path.write_text(json.dumps(self.manifest), encoding="utf-8")
        errors = milestone_runner.validate_manifest(self.root, self.path, self.ledger, "a" * 40)
        self.assertTrue(any("SHA-256 mismatch" in error for error in errors))

    def test_commit_mismatch_blocks(self):
        errors = milestone_runner.validate_manifest(self.root, self.path, self.ledger, "b" * 40)
        self.assertTrue(any("does not match" in error for error in errors))

    def test_open_gate_blocks(self):
        self.ledger["gates"]["G2"]["status"] = "pending"
        self.assertTrue(milestone_runner.validate_ledger(self.ledger))

    def test_path_escape_blocks(self):
        self.manifest["console"]["evidence_files"][0]["path"] = "../outside.log"
        self.path.write_text(json.dumps(self.manifest), encoding="utf-8")
        errors = milestone_runner.validate_manifest(self.root, self.path, self.ledger, "a" * 40)
        self.assertTrue(any("escapes repository root" in error for error in errors))
    def _make_distribution(self):
        repo_root = Path(__file__).resolve().parents[2]
        validator_dir = self.root / "tools" / "release"
        validator_dir.mkdir(parents=True)
        for helper in ("split_release.py", "verify_split_release.py", "verify_release_assets.py"):
            shutil.copy2(repo_root / "tools" / "release" / helper, validator_dir / helper)
        source = self.root / "source-xex"
        out = self.root / "release-assets"
        source.mkdir()
        (source / "StrongholdHD.xex").write_bytes(b"XEX2 fixture payload")
        readme = self.root / "README.md"
        readme.write_text("Test installation guide", encoding="utf-8")
        subprocess.run(["bash", str(repo_root / "tools/release/package_distribution.sh"),
            str(source), str(readme), str(out), "test", "a" * 40], check=True)
        return out

    def test_staged_distribution_passes(self):
        out = self._make_distribution()
        self.assertFalse((out / "StrongholdHD.xex").exists())
        self.assertEqual(milestone_runner.validate_distribution(self.root, out, self.ledger), [])

    def test_staged_distribution_hash_and_xex_magic_mismatch_block(self):
        out = self._make_distribution()
        archive_path = out / "StrongholdHD-XEX2-FreeBoot.zip"
        rewritten = out / "corrupted.zip"
        with zipfile.ZipFile(archive_path, "r") as source:
            with zipfile.ZipFile(rewritten, "w") as target:
                for item in source.infolist():
                    payload = source.read(item.filename)
                    if item.filename == "StrongholdHD/StrongholdHD.xex":
                        payload = b"corrupted payload"
                    target.writestr(item, payload)
        rewritten.replace(archive_path)
        errors = milestone_runner.validate_distribution(self.root, out, self.ledger)
        self.assertTrue(any("checksum mismatch" in error for error in errors), errors)
        self.assertTrue(any("does not have XEX2 magic" in error for error in errors), errors)


if __name__ == "__main__":
    unittest.main()
