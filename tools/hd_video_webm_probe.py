#!/usr/bin/env python3
"""Probe extracted WebM assets without copying media into the repository.

Records SHA-256, container/stream metadata and a bounded FFmpeg decode smoke test.
Only the JSON metadata report is intended to be retained as a CI artifact.
"""
from __future__ import annotations

import argparse
import collections
import hashlib
import json
import subprocess
import sys
from fractions import Fraction
from pathlib import Path
from typing import Any


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def number(value: Any) -> float | None:
    try:
        if value is None or value in ("N/A", "0/0", ""):
            return None
        return float(value)
    except (TypeError, ValueError):
        return None


def frame_rate(value: Any) -> float | None:
    try:
        if value is None or value in ("N/A", "0/0", ""):
            return None
        return float(Fraction(str(value)))
    except (ValueError, ZeroDivisionError):
        return None


def run_json(command: list[str], timeout: int = 60) -> dict[str, Any]:
    result = subprocess.run(
        command, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        text=True, encoding="utf-8", errors="replace", timeout=timeout,
        check=False,
    )
    if result.returncode != 0:
        detail = result.stderr.strip()[-1800:]
        raise RuntimeError(f"command exit={result.returncode}: {detail}")
    try:
        return json.loads(result.stdout)
    except json.JSONDecodeError as error:
        raise RuntimeError(f"tool returned invalid JSON: {error}") from error


def quality_class(width: int, height: int) -> str:
    if width >= 3840 and height >= 2160:
        return "UHD_4K_or_higher"
    if width >= 1920 and height >= 1080:
        return "FHD_1080p_or_higher"
    if width >= 1280 and height >= 720:
        return "HD_720p_or_higher"
    return "below_720p"


def probe_one(path: Path, root: Path) -> dict[str, Any]:
    raw = run_json([
        "ffprobe", "-v", "error", "-show_entries",
        "format=filename,format_name,duration,size,bit_rate:"
        "stream=index,codec_type,codec_name,profile,width,height,pix_fmt,"
        "r_frame_rate,avg_frame_rate,nb_frames,duration,bit_rate,"
        "sample_rate,channels,channel_layout,color_space,color_transfer,"
        "color_primaries",
        "-of", "json", str(path),
    ])
    streams = raw.get("streams", [])
    videos = [item for item in streams if item.get("codec_type") == "video"]
    audios = [item for item in streams if item.get("codec_type") == "audio"]
    video_rows = []
    for item in videos:
        width = int(item.get("width") or 0)
        height = int(item.get("height") or 0)
        video_rows.append({
            "stream_index": item.get("index"),
            "codec": item.get("codec_name"),
            "profile": item.get("profile"),
            "width": width,
            "height": height,
            "quality_class": quality_class(width, height) if width and height else "unknown",
            "pixel_format": item.get("pix_fmt"),
            "avg_fps": frame_rate(item.get("avg_frame_rate")),
            "nominal_fps": frame_rate(item.get("r_frame_rate")),
            "frame_count": item.get("nb_frames"),
            "duration_seconds": number(item.get("duration")),
            "bit_rate": number(item.get("bit_rate")),
            "color_space": item.get("color_space"),
            "color_transfer": item.get("color_transfer"),
            "color_primaries": item.get("color_primaries"),
        })
    audio_rows = [{
        "stream_index": item.get("index"),
        "codec": item.get("codec_name"),
        "sample_rate": item.get("sample_rate"),
        "channels": item.get("channels"),
        "channel_layout": item.get("channel_layout"),
        "bit_rate": number(item.get("bit_rate")),
        "duration_seconds": number(item.get("duration")),
    } for item in audios]
    fmt = raw.get("format", {})
    return {
        "path": path.relative_to(root).as_posix(),
        "bytes": path.stat().st_size,
        "sha256": sha256_file(path),
        "container": fmt.get("format_name"),
        "duration_seconds": number(fmt.get("duration")),
        "container_bit_rate": number(fmt.get("bit_rate")),
        "video_stream_count": len(videos),
        "audio_stream_count": len(audios),
        "video": video_rows,
        "audio": audio_rows,
        "probe_status": "PASS" if videos else "NO_VIDEO_STREAM",
    }


def select_decode_samples(files: list[dict[str, Any]], limit: int) -> list[dict[str, Any]]:
    eligible = [row for row in files if row["video"]]
    selected: list[dict[str, Any]] = []
    seen: set[str] = set()

    def add(row: dict[str, Any] | None) -> None:
        if row is not None and row["path"] not in seen and len(selected) < limit:
            selected.append(row)
            seen.add(row["path"])

    by_codec: dict[str, dict[str, Any]] = {}
    for row in eligible:
        codec = str(row["video"][0].get("codec") or "unknown")
        current = by_codec.get(codec)
        current_pixels = (current["video"][0]["width"] * current["video"][0]["height"]) if current else -1
        pixels = row["video"][0]["width"] * row["video"][0]["height"]
        if current is None or pixels > current_pixels:
            by_codec[codec] = row
    for codec in sorted(by_codec):
        add(by_codec[codec])

    add(max(eligible, key=lambda row: max(
        (v["width"] * v["height"] for v in row["video"]), default=0), default=None))
    add(max(eligible, key=lambda row: row["duration_seconds"] or 0, default=None))
    add(max(eligible, key=lambda row: row["bytes"], default=None))
    return selected


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--decode-seconds", type=float, default=2.0)
    parser.add_argument("--decode-sample-limit", type=int, default=8)
    args = parser.parse_args()

    report: dict[str, Any] = {
        "schema_version": 1,
        "status": "FAIL",
        "policy": "extract to ephemeral CI storage; retain metadata only",
        "ffprobe_version": None,
        "ffmpeg_version": None,
        "file_count": 0,
        "total_bytes": 0,
        "codec_counts": {},
        "quality_class_counts": {},
        "avg_fps_buckets": {},
        "audio_codec_counts": {},
        "files": [],
        "decode_smoke": [],
        "errors": [],
    }
    try:
        root = args.root.resolve(strict=True)
        if args.decode_seconds <= 0 or args.decode_seconds > 10:
            raise ValueError("--decode-seconds must be >0 and <=10")
        if args.decode_sample_limit < 1 or args.decode_sample_limit > 16:
            raise ValueError("--decode-sample-limit must be 1..16")
        ffprobe_version = subprocess.run(
            ["ffprobe", "-version"], capture_output=True, text=True, check=True
        ).stdout.splitlines()[0]
        ffmpeg_version = subprocess.run(
            ["ffmpeg", "-version"], capture_output=True, text=True, check=True
        ).stdout.splitlines()[0]
        report["ffprobe_version"] = ffprobe_version
        report["ffmpeg_version"] = ffmpeg_version

        sources = sorted(
            path for path in root.rglob("*")
            if path.is_file() and path.suffix.lower() == ".webm"
        )
        report["file_count"] = len(sources)
        report["total_bytes"] = sum(path.stat().st_size for path in sources)
        if not sources:
            raise ValueError("no .webm files found after archive extraction")

        files = []
        for path in sources:
            try:
                files.append(probe_one(path, root))
            except (OSError, RuntimeError, subprocess.TimeoutExpired) as error:
                report["errors"].append({"path": path.relative_to(root).as_posix(), "error": str(error)})

        report["files"] = files
        codec_counts: collections.Counter[str] = collections.Counter()
        quality_counts: collections.Counter[str] = collections.Counter()
        fps_counts: collections.Counter[str] = collections.Counter()
        audio_counts: collections.Counter[str] = collections.Counter()
        for row in files:
            for stream in row["video"]:
                codec_counts[str(stream.get("codec") or "unknown")] += 1
                quality_counts[str(stream.get("quality_class") or "unknown")] += 1
                fps = stream.get("avg_fps")
                fps_counts["unknown" if fps is None else f"{fps:.3g} fps"] += 1
            for stream in row["audio"]:
                audio_counts[str(stream.get("codec") or "unknown")] += 1
        report["codec_counts"] = dict(sorted(codec_counts.items()))
        report["quality_class_counts"] = dict(sorted(quality_counts.items()))
        report["avg_fps_buckets"] = dict(sorted(fps_counts.items()))
        report["audio_codec_counts"] = dict(sorted(audio_counts.items()))

        samples = select_decode_samples(files, args.decode_sample_limit)
        smoke_rows = []
        for row in samples:
            path = root / Path(row["path"])
            command = [
                "ffmpeg", "-hide_banner", "-nostdin", "-v", "error",
                "-i", str(path), "-t", f"{args.decode_seconds:.3f}",
                "-map", "0:v:0", "-map", "0:a?", "-f", "null", "-",
            ]
            result = subprocess.run(
                command, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                text=True, encoding="utf-8", errors="replace",
                timeout=180, check=False,
            )
            smoke_rows.append({
                "path": row["path"],
                "source_sha256": row["sha256"],
                "seconds_requested": args.decode_seconds,
                "return_code": result.returncode,
                "status": "PASS" if result.returncode == 0 else "FAIL",
                "stderr_tail": result.stderr.strip()[-1800:],
            })
        report["decode_smoke"] = smoke_rows
        report["status"] = "PASS" if (
            len(files) == len(sources)
            and all(row["probe_status"] == "PASS" for row in files)
            and not report["errors"]
            and all(row["status"] == "PASS" for row in smoke_rows)
        ) else "FAIL"
    except (OSError, ValueError, subprocess.CalledProcessError, subprocess.TimeoutExpired) as error:
        report["errors"].append({"error": str(error)})

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({key: report[key] for key in (
        "status", "file_count", "total_bytes", "codec_counts",
        "quality_class_counts", "avg_fps_buckets", "audio_codec_counts",
        "decode_smoke", "errors"
    )}, sort_keys=True))
    return 0 if report["status"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())
