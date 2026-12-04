#!/usr/bin/env python3
"""Verify that the public ARHIVE directory contains metadata only."""
from __future__ import annotations
import argparse
import json
import re
import subprocess
import sys
from pathlib import Path
from typing import Any

ARCHIVE_ROOT = "ARHIVE"
FORBIDDEN_SUFFIXES = {".rar", ".r00", ".r01", ".7z", ".zip", ".pak", ".gm1", ".tgx", ".map", ".bik", ".aud"}
HEX40 = re.compile(r"^[0-9a-f]{40}$")
HEX64 = re.compile(r"^[0-9a-f]{64}$")


def git_tree_paths(ref: str) -> list[str]:
    result = subprocess.run(
        ["git", "ls-tree", "-r", "-z", "--full-tree", ref, "--", ARCHIVE_ROOT],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
    )
    if result.returncode != 0:
        raise ValueError(result.stderr.decode("utf-8", "replace").strip() or "git ls-tree failed")
    paths: list[str] = []
    for entry in result.stdout.split(b"\0"):
        if not entry:
            continue
        try:
            metadata, raw_path = entry.split(b"\t", 1)
            mode, kind, _sha = metadata.split()
            path = raw_path.decode("utf-8")
        except (ValueError, UnicodeDecodeError) as error:
            raise ValueError("invalid Git tree entry under ARHIVE") from error
        if kind != b"blob" or mode not in {b"100644", b"100755"}:
            raise ValueError(f"non-regular public archive entry: {path}")
        paths.append(path)
    return sorted(paths)


def validate_lock(lock: dict[str, Any]) -> list[str]:
    if lock.get("schema") != 2 or lock.get("policy") != "PUBLIC_SOURCE_METADATA_ONLY":
        raise ValueError("unsupported public source metadata lock schema/policy")
    public_tree = lock.get("public_tree")
    if not isinstance(public_tree, dict):
        raise ValueError("public_tree metadata missing")
    allowed = public_tree.get("allowed_paths")
    if allowed != ["ARHIVE/README.md"]:
        raise ValueError("public ARHIVE allowed_paths must contain only ARHIVE/README.md")
    suffixes = public_tree.get("forbidden_suffixes")
    if not isinstance(suffixes, list) or not set(FORBIDDEN_SUFFIXES).issubset(set(suffixes)):
        raise ValueError("public payload suffix deny-list is incomplete")
    private = lock.get("private_source")
    if not isinstance(private, dict) or private.get("status") not in {"awaiting_private_source", "verified"}:
        raise ValueError("private_source status missing or invalid")
    if private["status"] == "awaiting_private_source":
        if private.get("repository") is not None or private.get("commit") is not None or private.get("manifest_sha256") is not None:
            raise ValueError("awaiting_private_source cannot claim repository, commit or manifest SHA-256")
    else:
        if not isinstance(private.get("repository"), str) or not private["repository"]:
            raise ValueError("verified private source requires repository")
        if not HEX40.fullmatch(private.get("commit", "")):
            raise ValueError("verified private source requires a 40-hex immutable commit")
        if not HEX64.fullmatch(private.get("manifest_sha256", "")):
            raise ValueError("verified private source requires a SHA-256 manifest digest")
        if private.get("manifest_path") != "SHA256SUMS.txt":
            raise ValueError("verified private source must use SHA256SUMS.txt")
    historical = lock.get("historical_archive_inventory")
    if not isinstance(historical, dict) or historical.get("status") != "removed_from_current_public_tree":
        raise ValueError("historical archive inventory must be metadata-only and marked removed")
    return allowed


def verify(lock: dict[str, Any], ref: str) -> None:
    allowed = validate_lock(lock)
    actual = git_tree_paths(ref)
    forbidden = [path for path in actual if Path(path).suffix.lower() in FORBIDDEN_SUFFIXES]
    if forbidden:
        raise ValueError(f"forbidden proprietary payloads tracked under ARHIVE: {forbidden}")
    if actual != allowed:
        missing = sorted(set(allowed) - set(actual))
        extra = sorted(set(actual) - set(allowed))
        raise ValueError(f"public ARHIVE tree mismatch missing={missing} extra={extra}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lock", type=Path, default=Path("ARHIVE_LOCK.json"))
    parser.add_argument("--ref", default="HEAD")
    args = parser.parse_args()
    try:
        lock = json.loads(args.lock.read_text(encoding="utf-8"))
        verify(lock, args.ref)
    except (OSError, UnicodeDecodeError, json.JSONDecodeError, KeyError, TypeError, ValueError) as error:
        print(f"PUBLIC_SOURCE_LOCK_FAIL: {error}", file=sys.stderr)
        return 1
    print(f"PUBLIC_SOURCE_LOCK_PASS: metadata-only ARHIVE; private_source={lock['private_source']['status']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
