#!/usr/bin/env python3
"""Validate SOURCE_LOCK private-source fail-closed behavior."""
import json, subprocess, sys, tempfile
from pathlib import Path
validator = Path("tools/release/verify_source_lock.py")
lock_path = Path("SOURCE_LOCK.json")
verified = subprocess.run([sys.executable, str(validator), str(lock_path), "--check-private-state"], capture_output=True, text=True, check=True)
assert "USER_LIBRARY_SNAPSHOT_VALID assets=837" in verified.stdout
assert "PRIVATE_SOURCE_PENDING required_files=2" in verified.stdout
lock = json.loads(lock_path.read_text(encoding="utf-8"))
assert lock["user_library_snapshot"]["corrected_bake_candidate"]["pixel_mismatches"] == 0
assert lock["derived_recovery"]["derived_local_atlas"]["clipped_pixels"] == 180
lock = json.loads(lock_path.read_text(encoding="utf-8"))
lock["private_asset_source"]["repository"] = "public/repo"
with tempfile.TemporaryDirectory() as directory:
    candidate = Path(directory) / "bad.json"
    candidate.write_text(json.dumps(lock), encoding="utf-8")
    result = subprocess.run([sys.executable, str(validator), str(candidate), "--check-private-state"], capture_output=True, text=True)
    assert result.returncode != 0, "pending source accepted a repository claim"
print("SOURCE_LOCK_PRIVATE_STATE_TEST_PASS")
