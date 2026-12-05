#!/usr/bin/env python3
"""Stage an original Stronghold App_Executables tree for the Xbox 360 port.

The safe default is byte-preserving: no proprietary asset is re-encoded,
renamed, flattened, or silently discarded. Unsupported runtime formats are
still copied and explicitly marked in the manifest for later adapter work.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import sys
from pathlib import Path

MAP_PREVIEW_ONLY = {".map"}
RUNTIME_PROBE_ONLY = {".mlb", ".tex"}
HOST_BAKE_INPUTS = {".gm1", ".tgx"}
VIDEO_PENDING = {".bik", ".bk2"}


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def classify(path: Path) -> str:
    suffix = path.suffix.lower()
    if suffix in MAP_PREVIEW_ONLY:
        return "COPY_ORIGINAL_MAP_PARSER_PREVIEW_ONLY"
    if suffix in RUNTIME_PROBE_ONLY:
        return "COPY_ORIGINAL_RUNTIME_PROBE_ONLY"
    if suffix in HOST_BAKE_INPUTS:
        return "COPY_ORIGINAL_HOST_BAKE_INPUT_RUNTIME_ADAPTER_PENDING"
    if suffix in VIDEO_PENDING:
        return "COPY_ORIGINAL_VIDEO_ADAPTER_PENDING"
    return "COPY_ORIGINAL_FORMAT_REVIEW_REQUIRED"


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Byte-preserving staging of original Stronghold game data."
    )
    parser.add_argument("source", type=Path,
                        help="Extracted App_Executables directory")
    parser.add_argument("destination", type=Path,
                        help="Xbox 360 output data/ directory")
    parser.add_argument("--manifest", type=Path,
                        help="Manifest path (default: sibling ASSET_MANIFEST.json)")
    args = parser.parse_args()

    source = args.source.resolve()
    destination = args.destination.resolve()
    manifest = (args.manifest.resolve() if args.manifest else
                destination.parent / "ASSET_MANIFEST.json")

    if not source.is_dir():
        parser.error(f"source directory does not exist: {source}")
    if source == destination or source in destination.parents:
        parser.error("destination must not be the source or a child of the source")
    if destination == source.parent or destination in source.parents:
        parser.error("destination must not contain or replace the source tree")

    files = sorted(p for p in source.rglob("*") if p.is_file())
    symlinks = [p for p in source.rglob("*") if p.is_symlink()]
    if symlinks:
        print(f"ERROR: refusing source tree containing {len(symlinks)} symlink(s)",
              file=sys.stderr)
        return 2
    if not files:
        print("ERROR: source tree is empty", file=sys.stderr)
        return 2

    destination.mkdir(parents=True, exist_ok=True)
    records = []
    copied = unchanged = 0

    for source_file in files:
        relative = source_file.relative_to(source)
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        source_hash = sha256(source_file)

        if target.is_file() and sha256(target) == source_hash:
            unchanged += 1
        else:
            shutil.copyfile(source_file, target)
            if sha256(target) != source_hash:
                print(f"ERROR: post-copy SHA-256 mismatch: {relative}",
                      file=sys.stderr)
                return 3
            copied += 1

        records.append({
            "path": relative.as_posix(),
            "size": source_file.stat().st_size,
            "sha256": source_hash,
            "action": classify(source_file),
            "byte_identical": True,
        })

    payload = {
        "schema": "stronghold-xbox360-asset-staging-v1",
        "policy": "copy-original-bytes; no conversion; no flattening; no deletion",
        "source_name": source.name,
        "file_count": len(records),
        "copied": copied,
        "already_identical": unchanged,
        "files": records,
    }
    manifest.parent.mkdir(parents=True, exist_ok=True)
    manifest.write_text(json.dumps(payload, ensure_ascii=False, indent=2) + "\n",
                        encoding="utf-8")

    print(f"STAGED files={len(records)} copied={copied} identical={unchanged}")
    print(f"DATA={destination}")
    print(f"MANIFEST={manifest}")
    print("NOTE: copied files are not proof of runtime format support.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
