#!/usr/bin/env python3
"""Reject additions/removals/changes of proprietary payloads in public PR diffs.

Historically pinned ARHIVE blobs already present in the first parent are left
untouched and reported as legacy baseline paths. This check never changes,
moves or deletes source archives; it only prevents new public payload deltas.
"""
from __future__ import annotations

from pathlib import Path
import subprocess
import sys

FORBIDDEN_SUFFIXES = {
    ".rar", ".7z", ".zip", ".pak", ".gm1", ".tgx", ".map", ".bik", ".aud"
}


def git_bytes(*arguments: str) -> bytes:
    return subprocess.run(
        ["git", *arguments],
        check=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    ).stdout


def tree_paths(revision: str) -> dict[str, str]:
    """Return path -> blob SHA for a full recursive tree."""
    output = git_bytes("ls-tree", "-r", "-z", "--full-tree", revision)
    result: dict[str, str] = {}
    for record in output.split(b"\0"):
        if not record:
            continue
        metadata, raw_path = record.split(b"\t", 1)
        fields = metadata.decode("ascii").split()
        if len(fields) != 3 or fields[1] != "blob":
            continue
        path = raw_path.decode("utf-8", errors="strict")
        result[path] = fields[2]
    return result


def is_forbidden(path: str) -> bool:
    return Path(path).suffix.casefold() in FORBIDDEN_SUFFIXES


def main() -> int:
    try:
        head = git_bytes("rev-parse", "--verify", "HEAD").decode().strip()
        parent_result = subprocess.run(
            ["git", "rev-parse", "--verify", "HEAD^"],
            check=False,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        if parent_result.returncode != 0:
            raise RuntimeError("cannot identify first parent; fail-closed payload baseline unavailable")
        parent = parent_result.stdout.strip()
        previous = tree_paths(parent)
        current = tree_paths(head)
    except (OSError, subprocess.CalledProcessError, RuntimeError, UnicodeDecodeError) as error:
        print(f"PUBLIC_ASSET_EXCLUSION_FAIL: {error}", file=sys.stderr)
        return 1

    previous_protected = {path: sha for path, sha in previous.items() if is_forbidden(path)}
    current_protected = {path: sha for path, sha in current.items() if is_forbidden(path)}
    changed = sorted(
        path for path in set(previous_protected) | set(current_protected)
        if previous_protected.get(path) != current_protected.get(path)
    )
    if changed:
        print("FAIL: proprietary game payload changed in this public commit/merge:")
        for path in changed:
            print(path)
        return 1

    legacy_count = len(current_protected)
    print(
        "PASS: no proprietary payload path/hash delta "
        f"(legacy baseline payloads preserved unchanged={legacy_count})"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
