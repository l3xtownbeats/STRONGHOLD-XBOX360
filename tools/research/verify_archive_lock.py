#!/usr/bin/env python3
"""Fail closed when any file under ARHIVE/ is removed or modified.

The lock compares Git tree object IDs and modes, so it verifies exact file
identity without downloading or hashing the 1.57 GiB of archive blob content.
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path
from typing import Any

ARCHIVE_ROOT = "ARHIVE"


def git(*args: str) -> subprocess.CompletedProcess[bytes]:
    return subprocess.run(
        ["git", *args],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )


def git_text(*args: str) -> str:
    result = git(*args)
    if result.returncode != 0:
        raise ValueError(result.stderr.decode("utf-8", "replace").strip() or "git command failed")
    return result.stdout.decode("ascii", "strict").strip()


def read_lock(path: Path) -> dict[str, Any]:
    data = json.loads(path.read_text(encoding="utf-8"))
    if data.get("schema") != 1 or data.get("policy") != "IMMUTABLE_SOURCE_ARCHIVE_TREE":
        raise ValueError("unsupported or missing immutable archive lock marker")
    if not isinstance(data.get("protected_tree"), list) or not isinstance(data.get("sets"), list):
        raise ValueError("lock protected_tree/sets must be arrays")
    return data


def tree_inventory(ref: str) -> dict[str, tuple[str, str]]:
    result = git("ls-tree", "-r", "-z", "--full-tree", ref, "--", ARCHIVE_ROOT)
    if result.returncode != 0:
        raise ValueError(f"git ls-tree failed for {ref}: {result.stderr.decode('utf-8', 'replace').strip()}")
    actual: dict[str, tuple[str, str]] = {}
    for record in result.stdout.split(b"\0"):
        if not record:
            continue
        try:
            metadata, path_bytes = record.split(b"\t", 1)
            mode_raw, kind_raw, sha_raw = metadata.split()
            path = path_bytes.decode("utf-8")
            mode = mode_raw.decode("ascii")
            kind = kind_raw.decode("ascii")
            sha = sha_raw.decode("ascii")
        except (ValueError, UnicodeDecodeError) as error:
            raise ValueError(f"invalid tree entry: {record!r}") from error
        if kind != "blob" or mode not in {"100644", "100755"}:
            raise ValueError(f"non-regular file under ARHIVE is forbidden: {path}")
        if path in actual:
            raise ValueError(f"duplicate path in Git tree: {path}")
        actual[path] = (sha, mode)
    return actual


def expected_inventory(lock: dict[str, Any]) -> dict[str, tuple[str, str]]:
    expected: dict[str, tuple[str, str]] = {}
    for item in lock["protected_tree"]:
        path = item.get("path")
        sha = item.get("git_blob_sha1")
        mode = item.get("mode")
        size = item.get("size_bytes")
        if not isinstance(path, str) or not path.startswith(ARCHIVE_ROOT + "/"):
            raise ValueError(f"invalid locked path: {path!r}")
        if not isinstance(sha, str) or re.fullmatch(r"[0-9a-f]{40}", sha) is None:
            raise ValueError(f"invalid locked Git blob SHA for {path}")
        if mode not in {"100644", "100755"}:
            raise ValueError(f"invalid locked file mode for {path}")
        if not isinstance(size, int) or size < 0:
            raise ValueError(f"invalid locked size for {path}")
        if path in expected:
            raise ValueError(f"duplicate locked path: {path}")
        expected[path] = (sha, mode)
    if not expected:
        raise ValueError("lock protects no ARHIVE files")
    return expected


def verify_volume_sets(lock: dict[str, Any], expected: dict[str, tuple[str, str]]) -> None:
    rar_paths = {path for path in expected if path.lower().endswith(".rar")}
    covered: set[str] = set()
    for item in lock["sets"]:
        name = item["name"]
        prefix = item["prefix"]
        suffix = item["suffix"]
        count = int(item["expected_volumes"])
        matched = sorted(path for path in rar_paths if path.startswith(prefix) and path.endswith(suffix))
        pattern = re.compile(re.escape(prefix) + r"(\d+)" + re.escape(suffix) + r"$")
        numbers: list[int] = []
        for path in matched:
            match = pattern.fullmatch(path)
            if match is None:
                raise ValueError(f"{name}: malformed volume path: {path}")
            numbers.append(int(match.group(1)))
        if numbers != list(range(1, count + 1)):
            raise ValueError(f"{name}: expected volume sequence 1..{count}, got {numbers}")
        covered.update(matched)
    if covered != rar_paths:
        raise ValueError(f"unclassified RAR files under ARHIVE: {sorted(rar_paths - covered)}")
    if len(rar_paths) != int(lock["archive_volume_count"]):
        raise ValueError("locked RAR volume count is inconsistent")
    total = sum(int(item["size_bytes"]) for item in lock["protected_tree"]
                if item["path"].lower().endswith(".rar"))
    if total != int(lock["total_archive_bytes"]):
        raise ValueError("locked total RAR byte count is inconsistent")


def verify_base_immutable(base_ref: str, head_ref: str) -> None:
    base_tree = tree_inventory(base_ref)
    head_tree = tree_inventory(head_ref)
    if base_tree != head_tree:
        deleted = sorted(set(base_tree) - set(head_tree))
        added = sorted(set(head_tree) - set(base_tree))
        changed = sorted(path for path in set(base_tree) & set(head_tree)
                         if base_tree[path] != head_tree[path])
        detail = []
        if deleted:
            detail.append(f"deleted={deleted}")
        if added:
            detail.append(f"added={added}")
        if changed:
            detail.append(f"modified={changed}")
        raise ValueError("ARHIVE must never change: " + "; ".join(detail))

    base_lock = git("rev-parse", f"{base_ref}:ARHIVE_LOCK.json")
    if base_lock.returncode == 0:
        head_lock = git_text("rev-parse", f"{head_ref}:ARHIVE_LOCK.json")
        if head_lock != base_lock.stdout.decode("ascii").strip():
            raise ValueError("ARHIVE_LOCK.json must never be weakened, changed or deleted")


def verify(lock: dict[str, Any], ref: str) -> None:
    expected = expected_inventory(lock)
    actual = tree_inventory(ref)
    if actual != expected:
        missing = sorted(set(expected) - set(actual))
        extra = sorted(set(actual) - set(expected))
        changed = sorted(path for path in set(actual) & set(expected)
                         if actual[path] != expected[path])
        detail = []
        if missing:
            detail.append(f"deleted/missing={missing}")
        if extra:
            detail.append(f"added={extra}")
        if changed:
            detail.append(f"modified={changed}")
        raise ValueError("ARHIVE immutable lock mismatch: " + "; ".join(detail))
    verify_volume_sets(lock, expected)
    if len(expected) != len(lock["protected_tree"]):
        raise ValueError("lock file count mismatch")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lock", type=Path, default=Path("ARHIVE_LOCK.json"))
    parser.add_argument("--ref", default="HEAD")
    parser.add_argument("--base-ref")
    args = parser.parse_args()
    try:
        lock = read_lock(args.lock)
        verify(lock, args.ref)
        if args.base_ref and args.base_ref != "0000000000000000000000000000000000000000":
            verify_base_immutable(args.base_ref, args.ref)
    except (OSError, UnicodeDecodeError, json.JSONDecodeError, KeyError, TypeError, ValueError) as error:
        print(f"ARHIVE_LOCK_FAIL: {error}", file=sys.stderr)
        return 1
    print(
        f"ARHIVE_LOCK_PASS: {lock['archive_volume_count']} RAR volumes, "
        f"{lock['total_archive_bytes']} bytes; protected files={len(lock['protected_tree'])}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
