#!/usr/bin/env python3
"""Stage the complete, hash-verified HD VIDEO corpus as source-only media.

The 174 original WebM clips are preserved byte-for-byte under GameData/video-source.
This does not make VP8/Vorbis/Opus playable on Xbox 360; promotion to a runtime
path requires a separately validated console decoder or offline transcode.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shutil
from pathlib import Path, PurePosixPath
from typing import Any

EXPECTED_VIDEO_COUNT = 174
EXPECTED_SOURCE_VOLUME_COUNT = 21
EXPECTED_VIDEO_CODEC = "vp8"
ALLOWED_AUDIO_CODECS = {"vorbis", "opus"}
MANIFEST_NAME = "HD_VIDEO_SOURCE_SHA256.json"
SUMS_NAME = "HD_VIDEO_SOURCE_SHA256SUMS.txt"


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def safe_relative_path(value: str) -> PurePosixPath:
    if not isinstance(value, str) or not value or "\\" in value:
        raise ValueError(f"invalid POSIX relative path: {value!r}")
    path = PurePosixPath(value)
    if path.is_absolute() or any(part in ("", ".", "..") for part in path.parts):
        raise ValueError(f"unsafe relative path: {value!r}")
    return path


def validate_audit(
    audit: dict[str, Any],
    source_root: Path,
    expected_count: int = EXPECTED_VIDEO_COUNT,
) -> tuple[list[dict[str, Any]], dict[str, Any]]:
    if audit.get("schema") != "stronghold_hd_video_media_audit_v1":
        raise ValueError("audit schema must be stronghold_hd_video_media_audit_v1")
    source_set = audit.get("source_set", {})
    if (
        source_set.get("id") != "HD_VIDEO"
        or source_set.get("volume_count") != EXPECTED_SOURCE_VOLUME_COUNT
        or source_set.get("rar_crc_test") != "PASS"
        or source_set.get("extraction") != "PASS"
    ):
        raise ValueError("source must be the CRC-tested/extracted 21-volume HD_VIDEO set")

    extraction = audit.get("extraction", {})
    rows = extraction.get("files")
    if not isinstance(rows, list):
        raise ValueError("audit lacks the complete extracted-file inventory")

    selected: list[dict[str, Any]] = []
    seen: set[str] = set()
    audio_codecs: dict[str, int] = {}
    video_codecs: dict[str, int] = {}
    audio_files = 0

    for row in rows:
        if not isinstance(row, dict):
            raise ValueError("audit inventory entry must be an object")
        rel_value = row.get("path")
        rel = safe_relative_path(rel_value)
        if rel.suffix.casefold() != ".webm":
            continue
        key = rel.as_posix().casefold()
        if key in seen:
            raise ValueError(f"duplicate WebM path: {rel}")
        seen.add(key)

        size = row.get("bytes")
        digest = row.get("sha256")
        if not isinstance(size, int) or size <= 0:
            raise ValueError(f"invalid source size: {rel}")
        if (
            not isinstance(digest, str)
            or len(digest) != 64
            or any(ch not in "0123456789abcdef" for ch in digest)
        ):
            raise ValueError(f"invalid source SHA-256: {rel}")

        header = row.get("header", {})
        if header.get("container") != "WebM/EBML":
            raise ValueError(f"WebM/EBML header not verified: {rel}")
        probe = row.get("ffprobe", {})
        if probe.get("status") != "PASS":
            raise ValueError(f"ffprobe did not pass: {rel}")

        streams = probe.get("streams", [])
        videos = [
            item for item in streams
            if item.get("codec_type") == "video"
        ]
        audios = [
            item for item in streams
            if item.get("codec_type") == "audio"
        ]
        if len(videos) != 1 or str(videos[0].get("codec_name", "")).casefold() != EXPECTED_VIDEO_CODEC:
            raise ValueError(f"expected exactly one VP8 video stream: {rel}")
        video_codec = str(videos[0]["codec_name"]).casefold()
        video_codecs[video_codec] = video_codecs.get(video_codec, 0) + 1

        for audio in audios:
            codec = str(audio.get("codec_name", "")).casefold()
            if codec not in ALLOWED_AUDIO_CODECS:
                raise ValueError(f"unsupported/unverified HD VIDEO audio codec {codec!r}: {rel}")
            audio_codecs[codec] = audio_codecs.get(codec, 0) + 1
        if audios:
            audio_files += 1

        source = source_root.joinpath(*rel.parts)
        if source.is_symlink() or not source.is_file():
            raise ValueError(f"source WebM missing or symlinked: {rel}")
        if source.stat().st_size != size:
            raise ValueError(f"source WebM size mismatch: {rel}")
        if sha256_file(source) != digest:
            raise ValueError(f"source WebM SHA-256 mismatch: {rel}")

        selected.append({
            "source_path": rel.as_posix(),
            "target_path": (PurePosixPath("video-source") / rel).as_posix(),
            "size_bytes": size,
            "sha256": digest,
            "video_codec": video_codec,
            "audio_codecs": sorted({
                str(item.get("codec_name", "")).casefold() for item in audios
            }),
            "status": "source_only_not_runtime_playback",
        })

    if len(selected) != expected_count:
        raise ValueError(
            f"WebM inventory mismatch: expected {expected_count}, got {len(selected)}"
        )
    if video_codecs != {EXPECTED_VIDEO_CODEC: expected_count}:
        raise ValueError(f"unexpected video codec inventory: {video_codecs}")
    if audio_files > expected_count:
        raise ValueError("audio-file count exceeds total video-file count")

    selected.sort(key=lambda item: item["target_path"].casefold())
    summary = {
        "source_volume_count": source_set["volume_count"],
        "source_stored_bytes": source_set.get("stored_bytes"),
        "files": len(selected),
        "files_with_audio": audio_files,
        "files_without_audio": len(selected) - audio_files,
        "video_codec_counts": dict(sorted(video_codecs.items())),
        "audio_codec_stream_counts": dict(sorted(audio_codecs.items())),
        "runtime_promoted": False,
        "playback_supported": False,
    }
    return selected, summary


def stage_records(
    source_root: Path,
    data_root: Path,
    records: list[dict[str, Any]],
    *,
    dry_run: bool = False,
) -> dict[str, Any]:
    source_root = source_root.resolve(strict=True)
    data_root = data_root.resolve()
    if (
        data_root == source_root
        or source_root in data_root.parents
        or data_root in source_root.parents
    ):
        raise ValueError("source and destination trees must be disjoint")
    if data_root.exists() and data_root.is_symlink():
        raise ValueError("GameData root must not be a symlink")

    staged: list[dict[str, Any]] = []
    for item in records:
        source_rel = safe_relative_path(item["source_path"])
        target_rel = safe_relative_path(item["target_path"])
        if target_rel.parts[0] != "video-source":
            raise ValueError(f"WebM target escaped video-source/: {target_rel}")

        source = source_root.joinpath(*source_rel.parts)
        if source.is_symlink() or not source.is_file():
            raise ValueError(f"source WebM missing or symlinked: {source_rel}")
        if source.stat().st_size != item["size_bytes"] or sha256_file(source) != item["sha256"]:
            raise ValueError(f"source WebM identity changed: {source_rel}")

        target = data_root.joinpath(*target_rel.parts)
        if target.exists():
            if target.is_symlink() or not target.is_file():
                raise ValueError(f"destination collision is not a regular file: {target_rel}")
            if target.stat().st_size != item["size_bytes"] or sha256_file(target) != item["sha256"]:
                raise ValueError(f"refusing to overwrite different staged video: {target_rel}")
            status = "already_verified"
        elif dry_run:
            status = "dry_run"
        else:
            target.parent.mkdir(parents=True, exist_ok=True)
            temporary = target.with_name(target.name + ".stronghold-stage-tmp")
            try:
                shutil.copyfile(source, temporary)
                if temporary.stat().st_size != item["size_bytes"] or sha256_file(temporary) != item["sha256"]:
                    raise ValueError(f"copied WebM failed SHA-256 verification: {target_rel}")
                temporary.replace(target)
            finally:
                if temporary.exists():
                    temporary.unlink()
            status = "copied"
        staged.append({**item, "status": status})

    return {
        "files": staged,
        "count": len(staged),
        "total_bytes": sum(item["size_bytes"] for item in staged),
    }


def write_manifest(
    data_root: Path,
    source_summary: dict[str, Any],
    staged: dict[str, Any],
    audit_path: Path,
    audit_revision: str,
) -> dict[str, Any]:
    data_root.mkdir(parents=True, exist_ok=True)
    manifest = {
        "schema": "stronghold_hd_video_source_manifest_v1",
        "source_archive": "21-volume Stronghold HD VIDEO RAR5; CRC PASS",
        "source_audit_revision": audit_revision,
        "source_audit_sha256": sha256_file(audit_path),
        "source_summary": source_summary,
        "staged_summary": {
            "files": staged["count"],
            "bytes": staged["total_bytes"],
            "copied": sum(item["status"] == "copied" for item in staged["files"]),
            "already_verified": sum(item["status"] == "already_verified" for item in staged["files"]),
        },
        "runtime": {
            "status": "SOURCE_ONLY_NOT_RUNTIME_PLAYBACK",
            "runtime_promoted": False,
            "playback_supported": False,
            "video_codec": "VP8",
            "audio_codecs": ["Vorbis", "Opus"],
            "note": "Original WebM files are preserved for later Xbox-compatible playback/transcode work. Copying is not playback support.",
        },
        "assets": staged["files"],
    }
    manifest_path = data_root / MANIFEST_NAME
    manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    sums_path = data_root / SUMS_NAME
    with sums_path.open("w", encoding="utf-8", newline="\n") as stream:
        for item in staged["files"]:
            stream.write(f"{item['sha256']}  {item['target_path']}\n")
        stream.write(f"{sha256_file(manifest_path)}  {MANIFEST_NAME}\n")
    return manifest


def verify_video_manifest(
    data_root: Path,
    manifest_path: Path | None = None,
    *,
    expected_count: int = EXPECTED_VIDEO_COUNT,
) -> dict[str, Any]:
    root = data_root.resolve(strict=True)
    path = manifest_path or (root / MANIFEST_NAME)
    if path.is_symlink() or not path.is_file():
        raise ValueError("HD VIDEO source manifest missing or symlinked")
    manifest = json.loads(path.read_text(encoding="utf-8"))
    if manifest.get("schema") != "stronghold_hd_video_source_manifest_v1":
        raise ValueError("unsupported HD VIDEO source manifest schema")
    runtime = manifest.get("runtime", {})
    if runtime.get("runtime_promoted") is not False or runtime.get("playback_supported") is not False:
        raise ValueError("source-only HD VIDEO must not be marked runtime-playable")
    assets = manifest.get("assets")
    if not isinstance(assets, list) or len(assets) != expected_count:
        raise ValueError(f"expected {expected_count} staged WebM files")
    seen: set[str] = set()
    total_bytes = 0
    for item in assets:
        rel = safe_relative_path(item.get("target_path"))
        if rel.parts[0] != "video-source" or rel.suffix.casefold() != ".webm":
            raise ValueError(f"unsafe/non-WebM source target: {rel}")
        key = rel.as_posix().casefold()
        if key in seen:
            raise ValueError(f"duplicate staged WebM: {rel}")
        seen.add(key)
        target = root.joinpath(*rel.parts)
        size = item.get("size_bytes")
        digest = item.get("sha256")
        if target.is_symlink() or not target.is_file() or target.stat().st_size != size or sha256_file(target) != digest:
            raise ValueError(f"staged WebM missing/size/hash mismatch: {rel}")
        total_bytes += size
    summary = manifest.get("staged_summary", {})
    if summary.get("files") != len(assets) or summary.get("bytes") != total_bytes:
        raise ValueError("HD VIDEO staged summary mismatch")
    return {
        "files": len(assets),
        "bytes": total_bytes,
        "files_with_audio": manifest.get("source_summary", {}).get("files_with_audio"),
        "files_without_audio": manifest.get("source_summary", {}).get("files_without_audio"),
        "runtime_promoted": False,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--audit-json", type=Path, required=True)
    parser.add_argument("--data-root", type=Path, required=True)
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--expected-count", type=int, default=EXPECTED_VIDEO_COUNT)
    args = parser.parse_args()
    try:
        audit_path = args.audit_json.resolve(strict=True)
        audit = json.loads(audit_path.read_text(encoding="utf-8"))
        records, source_summary = validate_audit(
            audit, args.source_root, expected_count=args.expected_count
        )
        staged = stage_records(args.source_root, args.data_root, records, dry_run=args.dry_run)
        if not args.dry_run:
            write_manifest(
                args.data_root, source_summary, staged, audit_path,
                str(audit.get("repository_revision", "unknown")),
            )
            verified = verify_video_manifest(args.data_root)
            print(
                "HD_VIDEO_SOURCE_STAGE_PASS "
                f"files={verified['files']} bytes={verified['bytes']} "
                f"with_audio={verified['files_with_audio']} "
                f"without_audio={verified['files_without_audio']} runtime_promoted=0"
            )
        else:
            print(f"HD_VIDEO_SOURCE_STAGE_DRY_RUN files={staged['count']} bytes={staged['total_bytes']}")
    except (OSError, KeyError, TypeError, ValueError, json.JSONDecodeError) as error:
        parser.exit(1, f"HD_VIDEO_SOURCE_STAGE_FAIL: {error}\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
