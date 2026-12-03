#!/usr/bin/env python3
"""Fail-closed validator for independently observed Stronghold 1 paired-MAP G2 evidence."""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
from pathlib import Path
from typing import Any

HEX = re.compile(r"^[0-9a-f]{64}$")
REQUIRED_REPORTS = ("sections_csv", "changed_csv", "focus_csv")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def safe_file(root: Path, value: Any, label: str, errors: list[str]) -> Path | None:
    if not isinstance(value, str) or not value:
        errors.append(f"{label}: missing relative path")
        return None
    candidate = (root / value).resolve()
    try:
        candidate.relative_to(root.resolve())
    except ValueError:
        errors.append(f"{label}: path escapes evidence root")
        return None
    if not candidate.is_file() or candidate.stat().st_size == 0:
        errors.append(f"{label}: file missing or empty: {value}")
        return None
    return candidate


def validate(root: Path, manifest_path: Path) -> list[str]:
    errors: list[str] = []
    try:
        data = json.loads(manifest_path.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
        return [f"cannot read evidence manifest: {exc}"]
    if not isinstance(data, dict):
        return ["evidence manifest root must be a JSON object"]
    if data.get("schema_version") != 1:
        errors.append("schema_version must be 1")
    if data.get("source_game") != "Stronghold 1 (2001)":
        errors.append('source_game must be exactly "Stronghold 1 (2001)"')
    experiments = data.get("experiments")
    if not isinstance(experiments, list):
        return errors + ["experiments must be an array"]

    roles: dict[str, int] = {"training": 0, "held_out": 0}
    outcomes: dict[str, int] = {}
    seen_ids: set[str] = set()
    seen_pairs: set[tuple[str, str]] = set()
    for index, item in enumerate(experiments):
        prefix = f"experiments[{index}]"
        if not isinstance(item, dict):
            errors.append(f"{prefix}: expected object")
            continue
        exp_id = item.get("id")
        if not isinstance(exp_id, str) or not exp_id or exp_id in seen_ids:
            errors.append(f"{prefix}: id missing or duplicated")
        else:
            seen_ids.add(exp_id)
        role = item.get("role")
        if not isinstance(role, str) or role not in roles:
            errors.append(f"{prefix}: role must be training or held_out")
        else:
            roles[role] += 1
        map_name = item.get("map_name")
        editor = item.get("editor_version")
        operation = item.get("operation")
        outcome = item.get("visible_outcome")
        bounds = item.get("screen_bounds")
        for label, value in (("map_name", map_name), ("editor_version", editor),
                             ("operation", operation), ("visible_outcome", outcome)):
            if not isinstance(value, str) or not value.strip():
                errors.append(f"{prefix}: {label} must be independently documented")
        if isinstance(outcome, str) and outcome.strip():
            outcomes[outcome.strip()] = outcomes.get(outcome.strip(), 0) + 1
        if not isinstance(bounds, list) or len(bounds) != 4 or any(type(v) is not int for v in bounds):
            errors.append(f"{prefix}: screen_bounds must be [x1,y1,x2,y2] integers")
        else:
            x1, y1, x2, y2 = bounds
            if min(bounds) < 0 or x2 <= x1 or y2 <= y1 or x2 > 400 or y2 > 400:
                errors.append(f"{prefix}: screen_bounds outside 0..400 or empty")
        paths: dict[str, Path] = {}
        for field in ("baseline_map", "edited_map", "screenshot"):
            found = safe_file(root, item.get(field), f"{prefix}.{field}", errors)
            if found:
                paths[field] = found
        for field, path_key in (("baseline_sha256", "baseline_map"), ("edited_sha256", "edited_map")):
            expected = item.get(field)
            if not isinstance(expected, str) or not HEX.fullmatch(expected.lower()):
                errors.append(f"{prefix}.{field}: invalid SHA-256")
            elif path_key in paths and sha256(paths[path_key]) != expected.lower():
                errors.append(f"{prefix}.{field}: hash mismatch")
        if "baseline_map" in paths and "edited_map" in paths:
            pair = (sha256(paths["baseline_map"]), sha256(paths["edited_map"]))
            if pair[0] == pair[1]:
                errors.append(f"{prefix}: baseline and edited MAP are byte-identical")
            if pair in seen_pairs:
                errors.append(f"{prefix}: duplicate MAP pair")
            seen_pairs.add(pair)
        reports = item.get("reports")
        if not isinstance(reports, dict):
            errors.append(f"{prefix}.reports: missing report object")
        else:
            for field in REQUIRED_REPORTS:
                safe_file(root, reports.get(field), f"{prefix}.reports.{field}", errors)

    if roles["training"] < 3:
        errors.append("need at least 3 independent training pairs")
    if roles["held_out"] < 1:
        errors.append("need at least 1 held-out pair")
    if len(outcomes) < 2:
        errors.append("need at least 2 independently observed terrain/texture outcomes")
    if any(count < 2 for count in outcomes.values()):
        errors.append("each observed outcome needs at least 2 independent repetitions")
    if data.get("mapping_rule") is None or not isinstance(data.get("mapping_rule"), str) or not data["mapping_rule"].strip():
        errors.append("mapping_rule must document a falsifiable proposed rule")
    predictions = data.get("held_out_predictions")
    if not isinstance(predictions, list) or len(predictions) != roles["held_out"]:
        errors.append("held_out_predictions must contain one prediction per held-out pair")
    else:
        expected_ids = {x.get("id") for x in experiments if isinstance(x, dict) and x.get("role") == "held_out"}
        predicted_ids = set()
        for row in predictions:
            if not isinstance(row, dict) or not isinstance(row.get("experiment_id"), str):
                errors.append("held-out prediction row is malformed")
                continue
            predicted_ids.add(row["experiment_id"])
            actual = next((x.get("visible_outcome") for x in experiments
                           if isinstance(x, dict) and x.get("id") == row["experiment_id"]), None)
            if row.get("predicted_outcome") != actual:
                errors.append(f"held-out prediction mismatch for {row['experiment_id']}")
        if predicted_ids != expected_ids:
            errors.append("held-out predictions do not cover the exact held-out pair set")
    # R16: consumed holdouts are append-only audit records and can never be
    # presented as held-out again. Once revealed, the pair must be promoted
    # into the training set; every later holdout must have a new experiment ID.
    history = data.get("holdout_history")
    if not isinstance(history, list):
        errors.append("holdout_history must be an array (use [] before the first holdout is consumed)")
    else:
        training_ids = {x.get("id") for x in experiments
                        if isinstance(x, dict) and x.get("role") == "training"}
        held_out_ids = {x.get("id") for x in experiments
                        if isinstance(x, dict) and x.get("role") == "held_out"}
        history_ids: set[str] = set()
        required_history_fields = (
            "first_use_revision", "predicted_outcome", "revealed_outcome",
            "promoted_to_training_revision",
        )
        for index, row in enumerate(history):
            prefix = f"holdout_history[{index}]"
            if not isinstance(row, dict):
                errors.append(f"{prefix}: expected object")
                continue
            pair_id = row.get("experiment_id")
            if not isinstance(pair_id, str) or not pair_id:
                errors.append(f"{prefix}.experiment_id: missing")
                continue
            if pair_id in history_ids:
                errors.append(f"{prefix}: consumed holdout ID is duplicated")
            history_ids.add(pair_id)
            if pair_id in held_out_ids:
                errors.append(f"{prefix}: consumed holdout {pair_id} is being reused as held_out")
            if pair_id not in training_ids:
                errors.append(f"{prefix}: consumed holdout {pair_id} must be promoted to role=training")
            for field in required_history_fields:
                value = row.get(field)
                if not isinstance(value, str) or not value.strip():
                    errors.append(f"{prefix}.{field}: required audit value missing")
            first = row.get("first_use_revision")
            promoted = row.get("promoted_to_training_revision")
            if isinstance(first, str) and isinstance(promoted, str) and first == promoted:
                errors.append(f"{prefix}: first-use and promotion revisions must be distinct")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("evidence_root", type=Path)
    parser.add_argument("--manifest", type=Path, default=Path("g2-evidence.json"))
    args = parser.parse_args()
    root = args.evidence_root.resolve()
    manifest = args.manifest if args.manifest.is_absolute() else root / args.manifest
    errors = validate(root, manifest)
    if errors:
        print("G2_EVIDENCE_BLOCKED: independent paired-MAP evidence incomplete/invalid", file=sys.stderr)
        for error in errors:
            print(f"- {error}", file=sys.stderr)
        return 2
    print("G2_EVIDENCE_BUNDLE_VALID: integrity and held-out predictions verified; human semantic review still required")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
