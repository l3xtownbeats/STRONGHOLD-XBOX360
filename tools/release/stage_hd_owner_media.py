#!/usr/bin/env python3
"""Stage verified owner-supplied HD WAV/RAW/BIK media into a local game data tree.

No codec conversion is performed. Every copied byte must match the metadata-only
audit generated from the CRC-tested 23-volume Stronghold HD source archive.
This tool never uploads or commits proprietary payloads.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import sys
from pathlib import Path, PurePosixPath
from typing import Any

HD_EXE_BYTES = 2_787_616
HD_EXE_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
EXPECTED_COUNTS = {"wav": 1933, "raw": 41, "bik": 95}
SOURCE_PREFIX = "Stronghold HD/"


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def safe_relative_path(value: str) -> PurePosixPath:
    rel = PurePosixPath(value)
    if (rel.is_absolute() or not rel.parts or
            any(part in ("", ".", "..") for part in rel.parts)):
        raise ValueError(f"unsafe relative path: {value!r}")
    return rel


def target_relative_path(source_path: str) -> PurePosixPath | None:
    if not source_path.startswith(SOURCE_PREFIX):
        return None
    rel = safe_relative_path(source_path[len(SOURCE_PREFIX):])
    parts = rel.parts
    if len(parts) < 2:
        return None
    lower = tuple(part.casefold() for part in parts)
    if lower[0] == "fx" and rel.suffix.casefold() == ".wav":
        return rel
    if lower[0] == "fx" and lower[1] == "music" and rel.suffix.casefold() == ".raw":
        return rel
    if lower[0] == "binks" and rel.suffix.casefold() == ".bik":
        return rel
    return None


def validate_audit(audit: dict[str, Any], source_root: Path) -> tuple[list[dict], dict]:
    if audit.get("schema") != "stronghold_hd_source_media_audit_v2":
        raise ValueError("audit schema must be stronghold_hd_source_media_audit_v2")
    source_set = audit.get("source_set", {})
    if (source_set.get("id") != "HD" or source_set.get("volume_count") != 23 or
            source_set.get("rar_crc") != "PASS" or source_set.get("extraction") != "PASS"):
        raise ValueError("source archive is not the CRC-tested/extracted 23-volume HD set")

    exe_info = audit.get("music_raw_stream_audit", {}).get("executable", {})
    if (exe_info.get("bytes") != HD_EXE_BYTES or
            exe_info.get("sha256") != HD_EXE_SHA256):
        raise ValueError("verified audit is not pinned to the expected original Stronghold.exe")

    exe_path = source_root / "Stronghold HD" / "Stronghold.exe"
    if exe_path.is_symlink() or not exe_path.is_file():
        raise ValueError("pinned Stronghold.exe missing or symlinked in source root")
    if exe_path.stat().st_size != HD_EXE_BYTES or sha256_file(exe_path) != HD_EXE_SHA256:
        raise ValueError("source-root Stronghold.exe identity does not match the pinned HD PE32")

    records = audit.get("extraction", {}).get("files")
    if not isinstance(records, list):
        raise ValueError("audit does not contain the complete extracted-file hash inventory")

    selected: list[dict] = []
    counts = {"wav": 0, "raw": 0, "bik": 0}
    for record in records:
        source_path = record.get("path")
        if not isinstance(source_path, str):
            raise ValueError("audit file entry has no path")
        relative = target_relative_path(source_path)
        if relative is None:
            continue
        suffix = relative.suffix.casefold().lstrip(".")
        if suffix not in counts:
            continue
        size = record.get("bytes")
        digest = record.get("sha256")
        if not isinstance(size, int) or size <= 0:
            raise ValueError(f"invalid audit size: {source_path}")
        if (not isinstance(digest, str) or len(digest) != 64 or
                any(c not in "0123456789abcdef" for c in digest)):
            raise ValueError(f"invalid audit SHA-256: {source_path}")
        selected.append({
            "source_path": source_path,
            "target_path": relative.as_posix(),
            "size_bytes": size,
            "sha256": digest,
            "kind": suffix,
        })
        counts[suffix] += 1

    if counts != EXPECTED_COUNTS:
        raise ValueError(
            f"verified media counts changed: expected {EXPECTED_COUNTS}, got {counts}"
        )
    music = audit.get("music_raw_stream_audit", {}).get("pe_music_name_table", {})
    if (music.get("raw_files_in_archive") != 41 or music.get("matched_present") != 41 or
            music.get("unreferenced_archive_raw") != []):
        raise ValueError("41 RAW files do not match the verified PE-to-archive audit")
    missing = music.get("missing_from_archive")
    if not isinstance(missing, list) or len(missing) != 4:
        raise ValueError("expected the four explicit missing PE music references to be recorded")

    source_paths = [x["source_path"].casefold() for x in selected]
    target_paths = [x["target_path"].casefold() for x in selected]
    if len(source_paths) != len(set(source_paths)) or len(target_paths) != len(set(target_paths)):
        raise ValueError("duplicate source or destination paths in media inventory")
    selected.sort(key=lambda item: item["target_path"].casefold())
    return selected, {"counts": counts, "missing_music_references": missing}


def stage_records(source_root: Path, data_root: Path, records: list[dict],
                  *, dry_run: bool = False) -> dict:
    source_root = source_root.resolve(strict=True)
    data_root = data_root.resolve()
    if (data_root == source_root or source_root in data_root.parents or
            data_root in source_root.parents):
        raise ValueError("destination and source trees must be disjoint")
    if data_root.exists() and data_root.is_symlink():
        raise ValueError("destination root must not be a symlink")

    staged = []
    for item in records:
        source_rel = safe_relative_path(item["source_path"])
        target_rel = safe_relative_path(item["target_path"])
        source = source_root.joinpath(*source_rel.parts)
        if source.is_symlink() or not source.is_file():
            raise ValueError(f"source file missing or symlinked: {item['source_path']}")
        if source.stat().st_size != item["size_bytes"]:
            raise ValueError(f"source size mismatch: {item['source_path']}")
        actual = sha256_file(source)
        if actual != item["sha256"]:
            raise ValueError(f"source SHA-256 mismatch: {item['source_path']}")

        target = data_root.joinpath(*target_rel.parts)
        if target.exists():
            if target.is_symlink() or not target.is_file():
                raise ValueError(f"destination collision is not a regular file: {target_rel}")
            if target.stat().st_size != item["size_bytes"] or sha256_file(target) != item["sha256"]:
                raise ValueError(f"refusing to overwrite different existing asset: {target_rel}")
            status = "already_verified"
        else:
            status = "dry_run" if dry_run else "copied"
            if not dry_run:
                target.parent.mkdir(parents=True, exist_ok=True)
                temporary = target.with_name(target.name + ".stronghold-stage-tmp")
                try:
                    shutil.copyfile(source, temporary)
                    if temporary.stat().st_size != item["size_bytes"] or sha256_file(temporary) != item["sha256"]:
                        raise ValueError(f"copy verification failed: {target_rel}")
                    temporary.replace(target)
                finally:
                    if temporary.exists():
                        temporary.unlink()
        staged.append({**item, "status": status})

    return {"files": staged, "count": len(staged),
            "total_bytes": sum(item["size_bytes"] for item in staged)}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, required=True,
                        help="root produced by extracting the verified 23-part HD archive")
    parser.add_argument("--audit-json", type=Path, required=True,
                        help="stronghold_hd_source_media_audit_v2 metadata report")
    parser.add_argument("--data-root", type=Path, required=True,
                        help="local StrongholdHD/data directory")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--output-manifest", type=Path,
                        help="optional manifest path; default is <data-root>/HD_MEDIA_SHA256.json")
    args = parser.parse_args()

    try:
        audit = json.loads(args.audit_json.read_text(encoding="utf-8"))
        records, source_summary = validate_audit(audit, args.source_root.resolve(strict=True))
        staged = stage_records(args.source_root, args.data_root, records, dry_run=args.dry_run)
        manifest = {
            "schema": "stronghold_hd_owner_media_manifest_v1",
            "source_archive": "23-volume Stronghold HD RAR5; CRC PASS",
            "source_executable_sha256": HD_EXE_SHA256,
            "source_audit_revision": audit.get("revision"),
            "source_audit_sha256": sha256_file(args.audit_json),
            "source_summary": source_summary,
            "staged_summary": {
                "files": staged["count"],
                "bytes": staged["total_bytes"],
                "copied": sum(x["status"] == "copied" for x in staged["files"]),
                "already_verified": sum(x["status"] == "already_verified" for x in staged["files"]),
                "dry_run": sum(x["status"] == "dry_run" for x in staged["files"]),
            },
            "assets": staged["files"],
            "notes": [
                "Files are copied byte-for-byte; no transcoding or re-encoding is done.",
                "41 RAW music files are referenced by the exact PE, but four additional PE-referenced music names are absent from this archive.",
                "RAW encoding is not proven and no music playback is claimed.",
                "WAV language/event mapping is not proven; filenames in fx/speech do not establish Russian coverage.",
                "BIK files are staged as original source media; the current XEX has no Bink playback path.",
                "This manifest is for local owner deployment only. Do not upload proprietary media into the public repository or public CI artifacts.",
            ],
        }
        output = args.output_manifest or (args.data_root / "HD_MEDIA_SHA256.json")
        if not args.dry_run:
            output.parent.mkdir(parents=True, exist_ok=True)
            output.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
            sums = output.with_name("HD_MEDIA_SHA256SUMS.txt")
            with sums.open("w", encoding="utf-8", newline="\n") as stream:
                for item in staged["files"]:
                    stream.write(f"{item['sha256']}  {item['target_path']}\n")
                stream.write(f"{sha256_file(output)}  {output.name}\n")
        print(
            "HD_OWNER_MEDIA_STAGE_" + ("DRY_RUN" if args.dry_run else "PASS") +
            f" wav={source_summary['counts']['wav']} raw={source_summary['counts']['raw']} "
            f"bik={source_summary['counts']['bik']} files={staged['count']} bytes={staged['total_bytes']}"
        )
        print("MISSING_PE_MUSIC=" + ", ".join(source_summary["missing_music_references"]))
        print(f"OUTPUT_DATA_ROOT={args.data_root}")
        if not args.dry_run:
            print(f"MANIFEST={output}")
    except (OSError, KeyError, TypeError, ValueError, json.JSONDecodeError) as error:
        parser.exit(1, f"HD_OWNER_MEDIA_STAGE_FAIL: {error}\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
