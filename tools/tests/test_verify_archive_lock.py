#!/usr/bin/env python3
"""Test metadata-only public archive policy and reject proprietary payload files."""
from __future__ import annotations
import json
import subprocess
import sys
import tempfile
from pathlib import Path

SCRIPT = Path("tools/research/verify_archive_lock.py").resolve()
WORKFLOW = Path(".github/workflows/archive-lock.yml").read_text(encoding="utf-8")
assert "if: ${{ github.event_name != 'pull_request' || github.event.pull_request.draft == false }}" in WORKFLOW
LOCK = {
    "schema": 2,
    "policy": "PUBLIC_SOURCE_METADATA_ONLY",
    "historical_archive_inventory": {
        "status": "removed_from_current_public_tree",
        "prior_volume_count": 63,
        "prior_total_bytes": 1572701953,
        "sets": [],
        "removed_in_commit": "a75a691420cabbac342d36c0d4248874913b1d4a",
        "note": "metadata only"
    },
    "public_tree": {
        "allowed_paths": ["ARHIVE/README.md"],
        "forbidden_suffixes": [".rar", ".r00", ".r01", ".7z", ".zip", ".pak", ".gm1", ".tgx", ".map", ".bik", ".aud"]
    },
    "private_source": {
        "status": "awaiting_private_source", "repository": None, "commit": None,
        "manifest_path": "SHA256SUMS.txt", "manifest_sha256": None
    }
}


def run(root: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(SCRIPT), "--lock", str(root / "ARHIVE_LOCK.json"), "--ref", "HEAD"],
        cwd=root, capture_output=True, text=True, check=False,
    )


def git(root: Path, *args: str) -> None:
    result = subprocess.run(["git", *args], cwd=root, capture_output=True, text=True, check=False)
    assert result.returncode == 0, result.stderr


with tempfile.TemporaryDirectory(prefix="stronghold-public-source-lock-") as temporary:
    root = Path(temporary)
    git(root, "init", "-q")
    git(root, "config", "user.name", "Public Source Lock Test")
    git(root, "config", "user.email", "source-lock@example.invalid")
    (root / "ARHIVE").mkdir()
    (root / "ARHIVE/README.md").write_text("metadata only\n", encoding="utf-8")
    (root / "ARHIVE_LOCK.json").write_text(json.dumps(LOCK, indent=2) + "\n", encoding="utf-8")
    git(root, "add", "ARHIVE", "ARHIVE_LOCK.json")
    git(root, "commit", "-qm", "metadata only baseline")
    passed = run(root)
    assert passed.returncode == 0, passed.stdout + passed.stderr

    (root / "ARHIVE/binks.part1.rar").write_bytes(b"not a real archive")
    git(root, "add", "ARHIVE/binks.part1.rar")
    git(root, "commit", "-qm", "forbidden archive")
    rar = run(root)
    assert rar.returncode == 1 and "forbidden proprietary payloads" in rar.stderr

    (root / "ARHIVE/binks.part1.rar").unlink()
    (root / "ARHIVE/tile_land8.gm1").write_bytes(b"not a real GM1")
    git(root, "add", "-A", "ARHIVE")
    git(root, "commit", "-qm", "forbidden GM1")
    gm1 = run(root)
    assert gm1.returncode == 1 and "forbidden proprietary payloads" in gm1.stderr

print("PASS: metadata-only public archive policy; RAR and GM1 payloads rejected")
