#!/usr/bin/env python3
"""Verify a local owner-staged Stronghold HD WAV/RAW/BIK manifest before packaging."""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
from typing import Any

HD_EXE_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
DEFAULT_COUNTS = {"wav": 1933, "raw": 41, "bik": 95}
MISSING_PE_MUSIC = [
    "demopiece 22k.raw",
    "german_easter1.raw",
    "stainedglass3.raw",
    "strhld2_22k.raw",
]


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def safe_target(value: str) -> PurePosixPath:
    path = PurePosixPath(value)
    if (path.is_absolute() or not path.parts or
            any(part in ("", ".", "..") for part in path.parts)):
        raise ValueError(f"unsafe target path: {value!r}")
    parts = tuple(part.casefold() for part in path.parts)
    suffix = path.suffix.casefold()
    if suffix == ".wav" and parts[0] == "fx":
        return path
    if suffix == ".raw" and len(parts) >= 2 and parts[0] == "fx" and parts[1] == "music":
        return path
    if suffix == ".bik" and parts[0] == "binks":
        return path
    raise ValueError(f"unsupported owner media target path: {value!r}")


def verify_manifest(data_root: Path, manifest_path: Path,
                    expected_counts: dict[str, int] = DEFAULT_COUNTS) -> dict[str, Any]:
    root = data_root.resolve(strict=True)
    if not root.is_dir():
        raise ValueError("data root must be a directory")
    if manifest_path.is_symlink() or not manifest_path.is_file():
        raise ValueError("media manifest missing or symlinked")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if manifest.get("schema") != "stronghold_hd_owner_media_manifest_v1":
        raise ValueError("unsupported owner media manifest schema")
    if manifest.get("source_executable_sha256") != HD_EXE_SHA256:
        raise ValueError("manifest is not pinned to the verified Stronghold HD executable")
    source_summary = manifest.get("source_summary", {})
    if source_summary.get("missing_music_references") != MISSING_PE_MUSIC:
        raise ValueError("manifest must disclose all four missing PE music references")

    assets = manifest.get("assets")
    if not isinstance(assets, list) or not assets:
        raise ValueError("empty or missing assets list")
    counts = {"wav": 0, "raw": 0, "bik": 0}
    seen = set()
    total_bytes = 0
    for item in assets:
        target_text = item.get("target_path")
        if not isinstance(target_text, str):
            raise ValueError("asset has no target_path")
        rel = safe_target(target_text)
        key = rel.as_posix().casefold()
        if key in seen:
            raise ValueError(f"duplicate media target: {target_text}")
        seen.add(key)
        suffix = rel.suffix.casefold().lstrip(".")
        counts[suffix] += 1
        size = item.get("size_bytes")
        digest = item.get("sha256")
        if not isinstance(size, int) or size <= 0:
            raise ValueError(f"invalid file size: {target_text}")
        if (not isinstance(digest, str) or len(digest) != 64 or
                any(ch not in "0123456789abcdef" for ch in digest)):
            raise ValueError(f"invalid SHA-256 field: {target_text}")
        path = root.joinpath(*rel.parts)
        if path.is_symlink() or not path.is_file():
            raise ValueError(f"staged media missing or symlinked: {target_text}")
        if path.stat().st_size != size:
            raise ValueError(f"staged media size mismatch: {target_text}")
        if sha256_file(path) != digest:
            raise ValueError(f"staged media SHA-256 mismatch: {target_text}")
        total_bytes += size

    if counts != expected_counts:
        raise ValueError(f"media inventory mismatch: expected {expected_counts}, got {counts}")
    summary = manifest.get("staged_summary", {})
    if summary.get("files") != len(assets) or summary.get("bytes") != total_bytes:
        raise ValueError("manifest staged_summary does not match the file inventory")
    return {"counts": counts, "files": len(assets), "bytes": total_bytes}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data_root", type=Path)
    parser.add_argument("manifest", nargs="?", type=Path)
    args = parser.parse_args()
    manifest = args.manifest or (args.data_root / "HD_MEDIA_SHA256.json")
    try:
        result = verify_manifest(args.data_root, manifest)
    except (OSError, KeyError, TypeError, ValueError, json.JSONDecodeError) as error:
        parser.exit(1, f"HD_MEDIA_MANIFEST_FAIL: {error}\n")
    print(
        "HD_MEDIA_MANIFEST_PASS "
        f"wav={result['counts']['wav']} raw={result['counts']['raw']} "
        f"bik={result['counts']['bik']} files={result['files']} bytes={result['bytes']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
