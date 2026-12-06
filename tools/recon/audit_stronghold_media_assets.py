#!/usr/bin/env python3
"""Inventory Stronghold HD media references vs files present in a source tree.

Standard-library only. Emits counts and missing path references; does not copy
or decode proprietary media.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
from collections import Counter, defaultdict
from pathlib import Path

MEDIA_EXTENSIONS = (".wav", ".raw", ".bik")
ASCII_RUN = re.compile(rb"[\x20-\x7e]{4,}")
MEDIA_REF = re.compile(
    r"([A-Za-z0-9_./\\ -]+\.(?:wav|raw|bik))", re.IGNORECASE
)


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def norm(value: str) -> str:
    value = value.replace("\\", "/").lstrip("./")
    return value.casefold()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", required=True, type=Path)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--source-archive-sha256")
    parser.add_argument("--source-archive-bytes", type=int)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()

    root = args.root.resolve()
    exe = args.exe.resolve()
    if not root.is_dir() or not exe.is_file():
        parser.error("--root must be a directory and --exe must be a file")

    files = []
    ext_counts = Counter()
    total_bytes = 0
    by_normalized_path = set()
    by_basename = set()
    for path in root.rglob("*"):
        if not path.is_file():
            continue
        rel = path.relative_to(root).as_posix()
        size = path.stat().st_size
        files.append((rel, size))
        ext_counts[path.suffix.lower()] += 1
        total_bytes += size
        by_normalized_path.add(norm(rel))
        by_basename.add(path.name.casefold())

    blob = exe.read_bytes()
    refs = defaultdict(set)
    for run in ASCII_RUN.findall(blob):
        text = run.decode("ascii", "ignore")
        for match in MEDIA_REF.finditer(text):
            value = match.group(1).strip()
            refs[Path(value).suffix.lower()].add(value)

    report_refs = {}
    for ext in MEDIA_EXTENSIONS:
        values = sorted(refs[ext], key=str.casefold)
        missing = []
        for value in values:
            normalized = norm(value)
            if normalized not in by_normalized_path and Path(normalized).name not in by_basename:
                missing.append(value)
        report_refs[ext] = {
            "unique_pe32_references": len(values),
            "files_present_in_source_tree": ext_counts[ext],
            "references_missing_from_source_tree": len(missing),
            "examples_missing": missing[:25],
        }

    result = {
        "audit": "Stronghold HD media asset presence audit",
        "source_archive_sha256": args.source_archive_sha256,
        "source_archive_bytes": args.source_archive_bytes,
        "source_tree_label": "private extracted source archive",
        "pe32": {
            "path": str(exe),
            "bytes": exe.stat().st_size,
            "sha256": sha256(exe),
        },
        "source_tree_inventory": {
            "file_count": len(files),
            "total_bytes": total_bytes,
            "extension_counts": dict(sorted(ext_counts.items())),
            "fx_directory_present": (root / "Stronghold HD" / "fx").is_dir()
                or (root / "fx").is_dir(),
            "miles_directory_present": (root / "Stronghold HD" / "miles").is_dir()
                or (root / "miles").is_dir(),
        },
        "media_reference_audit": report_refs,
        "supporting_binaries": {},
        "interpretation": (
            "A zero media-file count with nonzero PE32 media references means "
            "the supplied source tree is not a complete runtime asset set. "
            "Do not synthesize or substitute missing audio/video files."
        ),
    }
    for name in ("Mss32.dll", "binkw32.dll", "stronghold.mlb"):
        candidates = list(root.rglob(name))
        if candidates:
            path = candidates[0]
            result["supporting_binaries"][name] = {
                "bytes": path.stat().st_size,
                "sha256": sha256(path),
            }

    encoded = json.dumps(result, indent=2, ensure_ascii=False) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
