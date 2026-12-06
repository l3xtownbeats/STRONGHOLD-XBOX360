#!/usr/bin/env python3
"""Verify owner-authorized source archive blobs and their exclusion from releases."""
from __future__ import annotations
import argparse, json, re, subprocess, sys
from pathlib import Path
from typing import Any

HD_RE = re.compile(r"^ARHIVE/Stronghold HD\.part[0-9]{2}\.rar$")
VIDEO_RE = re.compile(r"^ARHIVE/Stronghold HD VIDEO\.part[0-9]{2}\.rar$")
DE_ASSETS_RE = re.compile(r"^ARHIVE/Assets DE\.part[0-9]{2}\.rar$")
DE_RESOURCES_RE = re.compile(r"^ARHIVE/resources\.assets\.part[0-9]{2}\.rar$")
DE_EXTRA_RE = re.compile(r"^ARHIVE/Resources\.rar$")
DE_TEXTURE_STREAM_RE = re.compile(r"^ARHIVE/resources\.assets\.part[0-9]{2}\.rar$")

def git_tree_entries(ref: str) -> dict[str, tuple[str, str]]:
    result = subprocess.run(
        ["git", "ls-tree", "-r", "-z", "--full-tree", ref, "--", "ARHIVE"],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)
    if result.returncode:
        raise ValueError(result.stderr.decode("utf-8", "replace").strip() or "git ls-tree failed")
    entries: dict[str, tuple[str, str]] = {}
    for raw in result.stdout.split(b"\0"):
        if not raw:
            continue
        try:
            meta, raw_path = raw.split(b"\t", 1)
            mode, kind, sha = meta.split()
            path = raw_path.decode("utf-8")
        except (ValueError, UnicodeDecodeError) as error:
            raise ValueError("invalid Git tree entry under ARHIVE") from error
        if kind != b"blob" or mode not in {b"100644", b"100755"}:
            raise ValueError(f"non-regular archive entry: {path}")
        entries[path] = (mode.decode("ascii"), sha.decode("ascii"))
    return entries

def validate_lock(lock: dict[str, Any]) -> dict[str, tuple[str, str]]:
    if lock.get("schema") != 3 or lock.get("policy") != "OWNER_AUTHORIZED_SOURCE_ARCHIVES_EXCLUDED_FROM_RELEASE":
        raise ValueError("unsupported source archive lock schema/policy")
    if lock.get("source_root") != "ARHIVE/":
        raise ValueError("source_root must be ARHIVE/")
    sets = lock.get("archive_sets")
    if not isinstance(sets, list) or len(sets) != 5:
        raise ValueError("archive_sets must define HD, HD_VIDEO, DE_ASSETS, DE_TEXTURE_STREAM and DE_BUILTIN_RESOURCES")
    set_counts = {item.get("id"): item.get("volume_count") for item in sets if isinstance(item, dict)}
    if set(set_counts) != {"HD", "HD_VIDEO", "DE_ASSETS", "DE_TEXTURE_STREAM", "DE_BUILTIN_RESOURCES"} or any(not isinstance(n, int) or n < 1 for n in set_counts.values()):
        raise ValueError(f"unexpected archive set counts: {set_counts}")
    files = lock.get("tracked_files")
    if not isinstance(files, list):
        raise ValueError("tracked_files missing")
    expected: dict[str, tuple[str, str]] = {}
    archive_counts = {"HD": 0, "HD_VIDEO": 0, "DE_ASSETS": 0, "DE_TEXTURE_STREAM": 0, "DE_BUILTIN_RESOURCES": 0}
    for item in files:
        if not isinstance(item, dict):
            raise ValueError("tracked_files entry must be an object")
        path, mode, sha = item.get("path"), item.get("mode"), item.get("git_blob_sha1")
        if not isinstance(path, str) or not isinstance(mode, str) or not isinstance(sha, str):
            raise ValueError("tracked_files entry lacks path/mode/git_blob_sha1")
        if mode not in {"100644", "100755"} or not re.fullmatch(r"[0-9a-f]{40}", sha):
            raise ValueError(f"invalid mode/blob SHA for {path}")
        size = item.get("size_bytes")
        if not isinstance(size, int) or size < 0:
            raise ValueError(f"invalid size_bytes for {path}")
        if path == "ARHIVE/README.md":
            pass
        elif HD_RE.fullmatch(path):
            archive_counts["HD"] += 1
            if item.get("set") != "HD": raise ValueError(f"wrong source set for {path}")
        elif VIDEO_RE.fullmatch(path):
            archive_counts["HD_VIDEO"] += 1
            if item.get("set") != "HD_VIDEO": raise ValueError(f"wrong source set for {path}")
        elif DE_ASSETS_RE.fullmatch(path):
            archive_counts["DE_ASSETS"] += 1
            if item.get("set") != "DE_ASSETS": raise ValueError(f"wrong source set for {path}")
        elif DE_TEXTURE_STREAM_RE.fullmatch(path):
            archive_counts["DE_TEXTURE_STREAM"] += 1
            if item.get("set") != "DE_TEXTURE_STREAM": raise ValueError(f"wrong source set for {path}")
        elif DE_EXTRA_RE.fullmatch(path):
            archive_counts["DE_BUILTIN_RESOURCES"] += 1
            if item.get("set") != "DE_BUILTIN_RESOURCES": raise ValueError(f"wrong source set for {path}")
        else:
            raise ValueError(f"unapproved source archive path: {path}")
        if path in expected: raise ValueError(f"duplicate lock path: {path}")
        expected[path] = (mode, sha)
    if archive_counts != set_counts:
        raise ValueError(f"volume count mismatch: {archive_counts}")
    if "ARHIVE/README.md" not in expected or len(expected) != 1 + sum(set_counts.values()):
        raise ValueError("lock must pin README plus every declared RAR volume")
    release = lock.get("release_exclusion")
    if not isinstance(release, dict) or release.get("include_source_archives") is not False:
        raise ValueError("release_exclusion must explicitly exclude source archives")
    if release.get("primary_executable") != "StrongholdHD.xex":
        raise ValueError("release primary executable must be StrongholdHD.xex")
    return expected

def verify(lock: dict[str, Any], ref: str) -> list[dict[str, str]]:
    expected = validate_lock(lock)
    actual = git_tree_entries(ref)
    missing = sorted(set(expected) - set(actual))
    extra = sorted(set(actual) - set(expected))
    changed = sorted(p for p in set(actual) & set(expected) if actual[p] != expected[p])
    pending = sorted(p for p in extra if DE_RESOURCES_RE.fullmatch(p) or DE_EXTRA_RE.fullmatch(p))
    unexpected = sorted(set(extra) - set(pending))
    if missing or unexpected or changed:
        raise ValueError(f"source archive tree mismatch missing={missing} extra={unexpected} changed={changed}")
    return [{"path": p, "git_blob_sha1": actual[p][1], "mode": actual[p][0]} for p in pending]

def main() -> int:
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lock",type=Path,default=Path("ARHIVE_LOCK.json"))
    parser.add_argument("--ref",default="HEAD")
    args=parser.parse_args()
    try:
        lock=json.loads(args.lock.read_text(encoding="utf-8")); pending=verify(lock,args.ref)
    except (OSError,UnicodeDecodeError,json.JSONDecodeError,KeyError,TypeError,ValueError) as error:
        print(f"SOURCE_ARCHIVE_LOCK_FAIL: {error}",file=sys.stderr); return 1
    total = sum(item["volume_count"] for item in json.loads(args.lock.read_text(encoding="utf-8"))["archive_sets"])
    print(f"SOURCE_ARCHIVE_LOCK_PASS: {total} pinned owner-authorized RAR volumes + README; excluded from release payloads")
    if pending:
        print("SOURCE_ARCHIVE_PENDING_CANDIDATES: " + json.dumps(pending, sort_keys=True))
    return 0
if __name__=="__main__": raise SystemExit(main())
