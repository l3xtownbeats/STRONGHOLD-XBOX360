#!/usr/bin/env python3
"""Verify archive-lock behavior using disposable synthetic files only.

This test never reads, writes, moves, renames, or deletes owner-supplied RARs.
"""
from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from pathlib import Path

SCRIPT = Path("tools/research/verify_archive_lock.py").resolve()


def git(root: Path, *args: str) -> str:
    result = subprocess.run(
        ["git", *args], cwd=root, capture_output=True, text=True, check=False
    )
    assert result.returncode == 0, result.stderr
    return result.stdout.strip()


def make_lock(root: Path) -> None:
    archive_dir = root / "ARHIVE"
    archive_dir.mkdir()
    payloads = {
        "ARHIVE/README.md": (b"synthetic archive lock fixture\n", None),
        "ARHIVE/Stronghold HD.part01.rar": (b"synthetic HD volume only\n", "HD"),
        "ARHIVE/Stronghold HD VIDEO.part01.rar": (b"synthetic VIDEO volume only\n", "HD_VIDEO"),
        "ARHIVE/Assets DE.part01.rar": (b"synthetic DE assets volume only\n", "DE_ASSETS"),
        "ARHIVE/resources.assets.part01.rar": (b"synthetic DE texture stream volume only\n", "DE_TEXTURE_STREAM"),
        "ARHIVE/Resources.rar": (b"synthetic DE builtin resources only\n", "DE_BUILTIN_RESOURCES"),
    }
    tracked = []
    for relative, (content, source_set) in payloads.items():
        path = root / relative
        path.write_bytes(content)
        entry = {
            "path": relative,
            "mode": "100644",
            "git_blob_sha1": git(root, "hash-object", relative),
            "size_bytes": len(content),
        }
        if source_set:
            entry["set"] = source_set
        tracked.append(entry)
    lock = {
        "schema": 3,
        "policy": "OWNER_AUTHORIZED_SOURCE_ARCHIVES_EXCLUDED_FROM_RELEASE",
        "source_root": "ARHIVE/",
        "archive_sets": [
            {"id": "HD", "filename_pattern": r"^ARHIVE/Stronghold HD\\.part[0-9]{2}\\.rar$", "volume_count": 1},
            {"id": "HD_VIDEO", "filename_pattern": r"^ARHIVE/Stronghold HD VIDEO\\.part[0-9]{2}\\.rar$", "volume_count": 1},
            {"id": "DE_ASSETS", "filename_pattern": r"^ARHIVE/Assets DE\\.part[0-9]{2}\\.rar$", "volume_count": 1},
            {"id": "DE_TEXTURE_STREAM", "filename_pattern": r"^ARHIVE/resources\\.assets\\.part[0-9]{2}\\.rar$", "volume_count": 1},
            {"id": "DE_BUILTIN_RESOURCES", "filename_pattern": r"^ARHIVE/Resources\\.rar$", "volume_count": 1},
        ],
        "tracked_files": tracked,
        "release_exclusion": {
            "include_source_archives": False,
            "primary_executable": "StrongholdHD.xex",
        },
    }
    (root / "ARHIVE_LOCK.json").write_text(
        json.dumps(lock, indent=2) + "\n", encoding="utf-8"
    )


def verify(root: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(SCRIPT), "--lock", "ARHIVE_LOCK.json", "--ref", "HEAD"],
        cwd=root,
        capture_output=True,
        text=True,
        check=False,
    )


with tempfile.TemporaryDirectory(prefix="stronghold-archive-lock-synthetic-") as temp:
    root = Path(temp)
    git(root, "init", "-q")
    git(root, "config", "user.name", "Synthetic Archive Lock Test")
    git(root, "config", "user.email", "archive-lock-test@example.invalid")
    make_lock(root)
    git(root, "add", "ARHIVE", "ARHIVE_LOCK.json")
    git(root, "commit", "-qm", "synthetic immutable archive baseline")

    clean = verify(root)
    assert clean.returncode == 0, clean.stdout + clean.stderr

    # New owner-uploaded DE resource candidates are surfaced for later pinning.
    candidate = root / "ARHIVE/resources.assets.part21.rar"
    candidate.write_bytes(b"synthetic pending DE resource candidate\\n")
    git(root, "add", "ARHIVE/resources.assets.part21.rar")
    git(root, "commit", "-qm", "synthetic unpinned resource candidate upload")
    pending = verify(root)
    assert pending.returncode == 0 and "SOURCE_ARCHIVE_PENDING_CANDIDATES" in pending.stdout, pending.stdout + pending.stderr

    # Mutate only a disposable synthetic RAR fixture and prove the lock detects it.
    synthetic = root / "ARHIVE/Stronghold HD.part01.rar"
    synthetic.write_bytes(b"synthetic HD volume changed in test only\n")
    git(root, "add", "ARHIVE/Stronghold HD.part01.rar")
    git(root, "commit", "-qm", "synthetic archive mutation")
    changed = verify(root)
    assert changed.returncode == 1 and "changed=" in changed.stderr, (
        changed.stdout + changed.stderr
    )

print("PASS: synthetic archive baseline accepted; synthetic RAR mutation rejected; owner archives untouched")
