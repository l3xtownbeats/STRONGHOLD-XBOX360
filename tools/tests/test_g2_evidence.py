#!/usr/bin/env python3
"""Tests for the fail-closed G2 evidence-bundle validator."""

import hashlib
import json
import tempfile
import unittest
from pathlib import Path

import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "release"))
# Load by file path because this tool is not a package.
import importlib.util
SPEC = importlib.util.spec_from_file_location("validate_g2_evidence", Path(__file__).resolve().parents[1] / "release" / "validate_g2_evidence.py")
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class G2EvidenceTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.experiments = []
        for i, (role, outcome) in enumerate([
            ("training", "grass"), ("training", "grass"),
            ("training", "sand"), ("training", "sand"),
            ("held_out", "grass")
        ]):
            base = self.root / f"base-{i}.map"
            edit = self.root / f"edit-{i}.map"
            shot = self.root / f"shot-{i}.png"
            base.write_bytes(f"baseline-{i}".encode())
            edit.write_bytes(f"edited-{i}".encode())
            shot.write_bytes(b"PNG fixture")
            reports = {}
            for key in ("sections_csv", "changed_csv", "focus_csv"):
                p = self.root / f"{key}-{i}.csv"
                p.write_text("fixture\n", encoding="utf-8")
                reports[key] = p.name
            self.experiments.append({
                "id": f"pair-{i}", "role": role, "map_name": f"map-{i}",
                "editor_version": "Stronghold 1 editor", "operation": f"paint {outcome}",
                "visible_outcome": outcome, "screen_bounds": [10, 10, 12, 12],
                "baseline_map": base.name, "edited_map": edit.name,
                "baseline_sha256": hashlib.sha256(base.read_bytes()).hexdigest(),
                "edited_sha256": hashlib.sha256(edit.read_bytes()).hexdigest(),
                "screenshot": shot.name, "reports": reports
            })
        self.data = {
            "schema_version": 1, "source_game": "Stronghold 1 (2001)",
            "experiments": self.experiments,
            "mapping_rule": "section tuple -> independently labelled outcome",
            "held_out_predictions": [{"experiment_id": "pair-4", "predicted_outcome": "grass"}],
            "holdout_history": []
        }
        self.manifest = self.root / "g2-evidence.json"
        self.write()

    def tearDown(self):
        self.temp.cleanup()

    def write(self):
        self.manifest.write_text(json.dumps(self.data), encoding="utf-8")

    def test_complete_bundle_passes_integrity_and_prediction_checks(self):
        self.assertEqual(MODULE.validate(self.root, self.manifest), [])

    def test_non_object_manifest_blocks_without_crashing(self):
        self.manifest.write_text("[]", encoding="utf-8")
        errors = MODULE.validate(self.root, self.manifest)
        self.assertTrue(any("root must be a JSON object" in e for e in errors))

    def test_unhashable_role_blocks_without_crashing(self):
        self.data["experiments"][0]["role"] = ["training"]
        self.write()
        errors = MODULE.validate(self.root, self.manifest)
        self.assertTrue(any("role must be training or held_out" in e for e in errors))

    def test_hash_tamper_blocks(self):
        (self.root / "edit-0.map").write_bytes(b"tampered")
        self.assertTrue(any("hash mismatch" in e for e in MODULE.validate(self.root, self.manifest)))

    def test_held_out_prediction_mismatch_blocks(self):
        self.data["held_out_predictions"][0]["predicted_outcome"] = "sand"
        self.write()
        self.assertTrue(any("prediction mismatch" in e for e in MODULE.validate(self.root, self.manifest)))

    def test_consumed_holdout_cannot_be_reused(self):
        self.data["holdout_history"] = [{
            "experiment_id": "pair-4", "first_use_revision": "rev-a",
            "predicted_outcome": "grass", "revealed_outcome": "grass",
            "promoted_to_training_revision": "rev-b"
        }]
        self.write()
        errors = MODULE.validate(self.root, self.manifest)
        self.assertTrue(any("reused as held_out" in e for e in errors))
        self.assertTrue(any("must be promoted to role=training" in e for e in errors))

    def test_consumed_holdout_requires_audit_history(self):
        self.data.pop("holdout_history")
        self.write()
        errors = MODULE.validate(self.root, self.manifest)
        self.assertTrue(any("holdout_history must be an array" in e for e in errors))

    def test_missing_repetition_blocks(self):
        self.data["experiments"] = self.data["experiments"][:3]
        self.data["held_out_predictions"] = []
        self.write()
        errors = MODULE.validate(self.root, self.manifest)
        self.assertTrue(any("at least 1 held-out" in e for e in errors))


if __name__ == "__main__":
    unittest.main()
