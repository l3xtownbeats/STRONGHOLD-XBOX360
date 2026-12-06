#!/usr/bin/env python3
"""Verify every staged GitHub Release asset is present, hashed and below 2 GiB."""
from __future__ import annotations
import argparse, hashlib, re
from pathlib import Path

MAX_RELEASE_ASSET_BYTES = 2 * 1024 * 1024 * 1024
LINE = re.compile(r"^([0-9a-f]{64})  (\S+)$")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--manifest", default="RELEASE_ASSET_SHA256.txt")
    args = parser.parse_args()
    root = args.directory.resolve()
    manifest = root / args.manifest
    entries = []
    seen = set()
    for number, line in enumerate(manifest.read_text(encoding="utf-8").splitlines(), 1):
        m = LINE.fullmatch(line)
        if not m:
            raise SystemExit(f"FAIL: malformed manifest line {number}")
        expected, name = m.groups()
        if Path(name).name != name or name in (".", "..") or "\\" in name:
            raise SystemExit(f"FAIL: unsafe asset name on line {number}")
        if name.lower().endswith(".xex"):
            raise SystemExit(
                f"FAIL: standalone executable asset is forbidden: {name}; "
                "publish the single F-1 folder ZIP instead"
            )
        if name in seen:
            raise SystemExit(f"FAIL: duplicate asset name {name}")
        seen.add(name)
        path = root / name
        if path.is_symlink() or not path.is_file():
            raise SystemExit(f"FAIL: release asset missing or not regular: {name}")
        size = path.stat().st_size
        if size <= 0 or size >= MAX_RELEASE_ASSET_BYTES:
            raise SystemExit(f"FAIL: asset size outside GitHub Release limit: {name} ({size})")
        digest = hashlib.sha256()
        with path.open("rb") as stream:
            for block in iter(lambda: stream.read(8 * 1024 * 1024), b""):
                digest.update(block)
        actual = digest.hexdigest()
        if actual != expected:
            raise SystemExit(f"FAIL: SHA-256 mismatch: {name}")
        entries.append((name, size, actual))
    if not entries:
        raise SystemExit("FAIL: empty release asset manifest")
    if len(entries) > 1000:
        raise SystemExit(f"FAIL: {len(entries)} assets exceeds GitHub's 1000 asset release limit")
    print(f"RELEASE_ASSET_LIMIT_PASS count={len(entries)} largest_bytes={max(x[1] for x in entries)}")
    for name, size, digest in entries:
        print(f"ASSET {name} bytes={size} sha256={digest}")

if __name__ == "__main__":
    main()
