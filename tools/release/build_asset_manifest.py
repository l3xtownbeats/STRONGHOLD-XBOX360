#!/usr/bin/env python3
"""Write a non-content SHA-256 manifest for explicitly selected private bake inputs."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        while True:
            block = stream.read(1024 * 1024)
            if not block:
                break
            digest.update(block)
    return digest.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--source-lock", type=Path, required=True)
    parser.add_argument("--asset", action="append", required=True,
                        help="relative path under source-root; may be repeated")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    try:
        lock = json.loads(args.source_lock.read_text(encoding="utf-8"))
        source_commit = lock["repository_commit"]
        if not isinstance(source_commit, str) or len(source_commit) != 40:
            raise ValueError("invalid SOURCE_LOCK repository_commit")
        root = args.source_root.resolve(strict=True)
        records = []
        seen: set[str] = set()
        for raw in args.asset:
            rel = PurePosixPath(raw)
            if rel.is_absolute() or not rel.parts or any(p in ("", ".", "..") for p in rel.parts):
                raise ValueError(f"asset path must be relative and traversal-free: {raw!r}")
            name = rel.as_posix()
            if name in seen:
                raise ValueError(f"duplicate asset path: {name}")
            seen.add(name)
            candidate = root.joinpath(*rel.parts)
            if candidate.is_symlink():
                raise ValueError(f"symlink asset rejected: {name}")
            path = candidate.resolve(strict=True)
            if root not in path.parents or not path.is_file():
                raise ValueError(f"asset is not a regular file below source-root: {name}")
            records.append({
                "path": name,
                "size_bytes": path.stat().st_size,
                "sha256": sha256_file(path),
            })
        records.sort(key=lambda item: item["path"])
        manifest = {
            "schema_version": 1,
            "source_lock_commit": source_commit,
            "manifest_scope": "selected CI format fixtures; not a complete game asset inventory",
            "assets": records,
        }
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\\n",
                               encoding="utf-8")
        print(f"ASSET_SHA256_MANIFEST_PASS files={len(records)} source_lock_commit={source_commit}")
        for item in records:
            print(f"ASSET_SHA256 path={item['path']} bytes={item['size_bytes']} sha256={item['sha256']}")
    except (OSError, KeyError, TypeError, ValueError, json.JSONDecodeError) as error:
        parser.exit(1, f"ASSET_SHA256_MANIFEST_FAIL: {error}\\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
