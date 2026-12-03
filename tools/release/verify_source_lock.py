#!/usr/bin/env python3
"""Verify repository-pinned source inputs and their immutable Git blob identities."""
from __future__ import annotations
import argparse, hashlib, json, re, subprocess
from pathlib import Path

HEX40 = re.compile(r"^[0-9a-f]{40}$")

def git_blob_sha1(path: Path, size: int) -> str:
    digest = hashlib.sha1()
    digest.update(f"blob {size}\0".encode("ascii"))
    with path.open("rb") as source:
        while True:
            block = source.read(8 * 1024 * 1024)
            if not block:
                break
            digest.update(block)
    return digest.hexdigest()

def validate_lock(lock):
    if lock.get("schema_version") != 1:
        raise ValueError("unsupported SOURCE_LOCK schema")
    if not HEX40.fullmatch(lock.get("repository_commit", "")):
        raise ValueError("invalid repository_commit")
    inputs = lock.get("repository_inputs")
    if not isinstance(inputs, list) or not inputs:
        raise ValueError("repository_inputs is missing or empty")
    seen = set()
    for item in inputs:
        path = item.get("path", "")
        if not path or Path(path).name != path or path in seen:
            raise ValueError(f"invalid or duplicate repository input path: {path!r}")
        seen.add(path)
        if not isinstance(item.get("size_bytes"), int) or item["size_bytes"] <= 0:
            raise ValueError(f"invalid source size for {path}")
        if not HEX40.fullmatch(item.get("git_blob_sha", "")):
            raise ValueError(f"invalid Git blob SHA for {path}")
    refs = lock.get("external_references", [])
    for ref in refs:
        if not ref.get("repository") or not ref.get("path"):
            raise ValueError(f"external reference missing repository/path: {ref}")
        if not HEX40.fullmatch(ref.get("commit", "")):
            raise ValueError(f"external reference is not commit-pinned: {ref.get('id')}")
    god = lock.get("pending_sources", {}).get("god_reference", {})
    if god.get("status") != "awaiting_source" or god.get("repository_path") is not None or god.get("sha256") is not None:
        raise ValueError("GOD source must remain explicitly awaiting_source until provenance and SHA-256 exist")
    return inputs

def verify_tree(lock, repo_root: Path, inputs):
    commit = lock["repository_commit"]
    for item in inputs:
        path = item["path"]
        result = subprocess.run(
            ["git", "-C", str(repo_root), "ls-tree", commit, "--", path],
            check=True, capture_output=True, text=True,
        )
        lines = [line for line in result.stdout.splitlines() if line]
        if len(lines) != 1:
            raise ValueError(f"locked source path absent or ambiguous in commit {commit}: {path}")
        metadata, actual_path = lines[0].split("\t", 1)
        fields = metadata.split()
        if len(fields) != 3 or fields[1] != "blob" or actual_path != path:
            raise ValueError(f"locked source is not a regular Git blob: {path}")
        if fields[2] != item["git_blob_sha"]:
            raise ValueError(f"Git tree blob SHA mismatch for {path}: {fields[2]}")
    print(f"SOURCE_LOCK_TREE_PASS commit={commit} files={len(inputs)}")

def verify_files(directory: Path, inputs):
    expected = {item["path"]: item for item in inputs}
    actual = {p.name for p in directory.iterdir() if p.is_file()}
    if actual != set(expected):
        missing = sorted(set(expected) - actual)
        extra = sorted(actual - set(expected))
        raise ValueError(f"source archive file set mismatch; missing={missing}, extra={extra}")
    for name, item in expected.items():
        path = directory / name
        size = path.stat().st_size
        if size != item["size_bytes"]:
            raise ValueError(f"source size mismatch for {name}: {size}")
        digest = git_blob_sha1(path, size)
        if digest != item["git_blob_sha"]:
            raise ValueError(f"source Git blob SHA mismatch for {name}: {digest}")
    print(f"SOURCE_LOCK_FILES_PASS files={len(expected)} git_blob_sha1=verified")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("lock", type=Path)
    parser.add_argument("--repo-root", type=Path, default=Path("."))
    parser.add_argument("--check-tree", action="store_true")
    parser.add_argument("--verify-files", type=Path)
    args = parser.parse_args()
    try:
        lock = json.loads(args.lock.read_text(encoding="utf-8"))
        inputs = validate_lock(lock)
        if not args.check_tree and args.verify_files is None:
            raise ValueError("select --check-tree and/or --verify-files")
        if args.check_tree:
            verify_tree(lock, args.repo_root.resolve(), inputs)
        if args.verify_files is not None:
            verify_files(args.verify_files.resolve(), inputs)
    except (OSError, ValueError, json.JSONDecodeError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"FAIL: {error}\n")

if __name__ == "__main__":
    main()
