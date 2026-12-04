#!/usr/bin/env python3
"""Create a sorted SHA-256 source manifest for a lawful local Stronghold data tree.

This only hashes files under data/. It does not unpack, scan, modify, upload or
bake any asset. Record the printed manifest digest alongside source provenance.
"""
from __future__ import annotations

import argparse
import concurrent.futures
import hashlib
import os
import sys
import tempfile
from pathlib import Path


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def source_files(data_root: Path) -> list[Path]:
    if data_root.is_symlink() or not data_root.is_dir():
        raise ValueError(f"data root must be a non-symlink directory: {data_root}")
    files: list[Path] = []
    for current, dirs, names in os.walk(data_root, followlinks=False):
        root = Path(current)
        for dirname in dirs:
            candidate = root / dirname
            if candidate.is_symlink():
                raise ValueError(f"symlinked directory is not allowed: {candidate}")
        for filename in names:
            candidate = root / filename
            if candidate.is_symlink() or not candidate.is_file():
                raise ValueError(f"non-regular source file is not allowed: {candidate}")
            files.append(candidate)
    if not files:
        raise ValueError("data root contains no regular files")
    return sorted(
        files,
        key=lambda item: (
            item.relative_to(data_root).as_posix().casefold(),
            item.relative_to(data_root).as_posix(),
        ),
    )


def create_manifest(asset_root: Path, output: Path, jobs: int) -> str:
    root = asset_root.resolve(strict=True)
    data_root = root / "data"
    if data_root.is_symlink() or not data_root.is_dir():
        raise ValueError("asset root must contain a real data/ directory")

    output_path = output if output.is_absolute() else root / output
    output_parent = output_path.parent.resolve(strict=True)
    output_path = output_parent / output_path.name
    if output_path.exists() or output_path.is_symlink():
        raise ValueError(f"manifest output already exists; refusing overwrite: {output_path}")
    try:
        output_path.relative_to(root)
    except ValueError as exc:
        raise ValueError("manifest output must be inside asset root") from exc
    try:
        output_path.relative_to(data_root)
    except ValueError:
        pass
    else:
        raise ValueError("manifest output must be outside data/")

    files = source_files(data_root)
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        hashes = list(pool.map(sha256_file, files))

    rows = [
        f"{digest}  {path.relative_to(root).as_posix()}"
        for path, digest in zip(files, hashes, strict=True)
    ]
    payload = ("\n".join(rows) + "\n").encode("utf-8")
    manifest_sha = hashlib.sha256(payload).hexdigest()

    fd, temporary_name = tempfile.mkstemp(
        prefix=f".{output_path.name}.tmp-",
        dir=output_parent,
    )
    try:
        with os.fdopen(fd, "wb") as stream:
            stream.write(payload)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary_name, output_path)
    except BaseException:
        try:
            os.unlink(temporary_name)
        except OSError:
            pass
        raise

    return manifest_sha


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--asset-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, default=Path("SHA256SUMS.txt"))
    parser.add_argument("--jobs", type=int, default=max(1, min(8, os.cpu_count() or 1)))
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    try:
        digest = create_manifest(args.asset_root, args.output, args.jobs)
    except (OSError, ValueError) as error:
        print(f"SOURCE_MANIFEST_FAIL: {error}", file=sys.stderr)
        return 2
    output = args.output if args.output.is_absolute() else args.asset_root.resolve() / args.output
    with output.open("r", encoding="utf-8") as stream:
        file_count = sum(1 for _ in stream)
    print(f"SOURCE_MANIFEST_PASS: files={file_count} sha256={digest} path={output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
