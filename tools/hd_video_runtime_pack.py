#!/usr/bin/env python3
"""Build a conservative Xbox 360 H.264 runtime rendition from WebM source masters.

The original WebM sources are read-only. The output preserves each source's aspect
ratio and native resolution up to 1280x720, never upscales, uses H.264 High@L3.1
4:2:0 at 30 fps, and converts existing audio to AAC-LC stereo 48 kHz.
"""
from __future__ import annotations

import argparse
import hashlib
from collections import Counter
import json
import subprocess
import sys
from fractions import Fraction
from pathlib import Path
from typing import Any

MAX_WIDTH = 1280
MAX_HEIGHT = 720
TARGET_FPS = 30.0


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def rational(value: Any) -> float | None:
    try:
        if value is None or value in ("N/A", "0/0", ""):
            return None
        return float(Fraction(str(value)))
    except (ValueError, ZeroDivisionError, TypeError):
        return None


def run_json(command: list[str], timeout: int = 60) -> dict[str, Any]:
    result = subprocess.run(
        command, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        text=True, encoding="utf-8", errors="replace", timeout=timeout,
        check=False,
    )
    if result.returncode:
        raise RuntimeError(result.stderr.strip()[-1800:] or f"exit={result.returncode}")
    return json.loads(result.stdout)


def probe(path: Path) -> dict[str, Any]:
    return run_json([
        "ffprobe", "-v", "error", "-show_entries",
        "format=duration,size:stream=index,codec_type,codec_name,profile,"
        "width,height,pix_fmt,avg_frame_rate,r_frame_rate,sample_rate,"
        "channels,channel_layout,level",
        "-of", "json", str(path),
    ])


def encode_one(source: Path, root: Path, output_root: Path,
               crf: int, max_rate: str, audio_rate: str,
               max_width: int, max_height: int, level: str,
               profile_label: str, preset: str,
               original_bik_names: set[str]) -> dict[str, Any]:
    relative = source.relative_to(root)
    # The original Stronghold runtime stores movies flat in binks/. The HD
    # archive groups the same stems into folders, so flatten by unique stem.
    # A preflight rejects duplicates before any output is written.
    asset_relative = Path(source.stem + ".mp4")
    destination = output_root / asset_relative
    original_bik_match = source.stem.casefold() in original_bik_names
    destination.parent.mkdir(parents=True, exist_ok=True)
    source_probe = probe(source)
    videos = [s for s in source_probe.get("streams", []) if s.get("codec_type") == "video"]
    audios = [s for s in source_probe.get("streams", []) if s.get("codec_type") == "audio"]
    if len(videos) != 1:
        raise RuntimeError(f"expected exactly one video stream, found {len(videos)}")
    video = videos[0]
    source_width, source_height = int(video.get("width") or 0), int(video.get("height") or 0)
    source_fps = rational(video.get("avg_frame_rate"))
    if source_width < 1 or source_height < 1 or source_fps is None:
        raise RuntimeError("source video dimensions or frame rate are missing")
    if abs(source_fps - TARGET_FPS) > 0.02:
        raise RuntimeError(f"unexpected source frame rate {source_fps}; refusing silent cadence change")

    output_filter = (
        f"scale=w='min({max_width},iw)':h='min({max_height},ih)':"
        "force_original_aspect_ratio=decrease:force_divisible_by=2:flags=lanczos"
    )
    command = [
        "ffmpeg", "-hide_banner", "-nostdin", "-y", "-v", "error",
        "-i", str(source),
        "-map", "0:v:0", "-map", "0:a?",
        "-vf", output_filter,
        "-c:v", "libx264", "-preset", preset, "-tune", "animation",
        "-profile:v", "high", "-level:v", level,
        "-pix_fmt", "yuv420p", "-r", "30", "-fps_mode", "cfr",
        "-g", "60", "-keyint_min", "60", "-sc_threshold", "0",
        "-crf", str(crf), "-maxrate", max_rate, "-bufsize", "12M",
        "-c:a", "aac", "-profile:a", "aac_low",
        "-b:a", audio_rate, "-ar", "48000", "-ac", "2",
        "-map_metadata", "-1", "-movflags", "+faststart",
        str(destination),
    ]
    completed = subprocess.run(
        command, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        text=True, encoding="utf-8", errors="replace",
        timeout=1200, check=False,
    )
    if completed.returncode:
        raise RuntimeError(completed.stderr.strip()[-2400:] or f"ffmpeg exit={completed.returncode}")

    output_probe = probe(destination)
    out_streams = output_probe.get("streams", [])
    out_video = [s for s in out_streams if s.get("codec_type") == "video"]
    out_audio = [s for s in out_streams if s.get("codec_type") == "audio"]
    if len(out_video) != 1:
        raise RuntimeError(f"output does not have exactly one video stream: {len(out_video)}")
    target = out_video[0]
    out_width, out_height = int(target.get("width") or 0), int(target.get("height") or 0)
    out_fps = rational(target.get("avg_frame_rate"))
    if (target.get("codec_name") != "h264" or target.get("pix_fmt") != "yuv420p"
            or out_width > max_width or out_height > max_height
            or out_width > source_width or out_height > source_height
            or out_fps is None or abs(out_fps - TARGET_FPS) > 0.02):
        raise RuntimeError(
            f"output validation failed: {target}; source={source_width}x{source_height}"
        )
    if audios:
        if (len(out_audio) != 1 or out_audio[0].get("codec_name") != "aac"
                or out_audio[0].get("sample_rate") != "48000"
                or int(out_audio[0].get("channels") or 0) != 2):
            raise RuntimeError(f"output audio validation failed: {out_audio}")

    # Decode a short segment of the finished runtime file, including audio if present.
    smoke = subprocess.run([
        "ffmpeg", "-hide_banner", "-nostdin", "-v", "error",
        "-i", str(destination), "-t", "0.5",
        "-map", "0:v:0", "-map", "0:a?", "-f", "null", "-",
    ], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
       text=True, encoding="utf-8", errors="replace",
       timeout=120, check=False)
    if smoke.returncode:
        raise RuntimeError("output decode smoke failed: " + smoke.stderr.strip()[-1800:])

    return {
        "source": relative.as_posix(),
        "runtime_asset_path": asset_relative.as_posix(),
        "legacy_bik_path": f"binks/{source.stem}.bik" if original_bik_match else None,
        "original_bik_name_match": original_bik_match,
        "runtime_tier": profile_label,
        "source_bytes": source.stat().st_size,
        "source_sha256": sha256_file(source),
        "source_codec": video.get("codec_name"),
        "source_resolution": [source_width, source_height],
        "source_fps": source_fps,
        "source_duration_seconds": rational(source_probe.get("format", {}).get("duration")),
        "source_audio_codecs": [s.get("codec_name") for s in audios],
        "runtime_file": destination.relative_to(output_root.parent.parent).as_posix(),
        "runtime_bytes": destination.stat().st_size,
        "runtime_sha256": sha256_file(destination),
        "runtime_codec": target.get("codec_name"),
        "runtime_codec_profile": target.get("profile"),
        "runtime_level": target.get("level"),
        "runtime_resolution": [out_width, out_height],
        "runtime_fps": out_fps,
        "runtime_pixel_format": target.get("pix_fmt"),
        "runtime_audio_codec": out_audio[0].get("codec_name") if out_audio else None,
        "runtime_audio_sample_rate": out_audio[0].get("sample_rate") if out_audio else None,
        "runtime_audio_channels": out_audio[0].get("channels") if out_audio else None,
        "decode_smoke": "PASS",
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True,
                        help="must be a fresh directory; receives data/binks/*.mp4 and manifest")
    parser.add_argument("--expected-count", type=int, default=174)
    parser.add_argument("--crf", type=int, default=18)
    parser.add_argument("--max-rate", default="6M")
    parser.add_argument("--audio-rate", default="160k")
    parser.add_argument("--preset", choices=("medium", "fast", "veryfast"), default="fast")
    args = parser.parse_args()

    report: dict[str, Any] = {
        "schema_version": 1,
        "status": "FAIL",
        "target": {
            "container": "MP4",
            "video_codec": "H.264/AVC",
            "profile": "High",
            "level": "3.1",
            "pixel_format": "yuv420p",
            "primary_720p30": {
                "directory": "data/binks/",
                "max_resolution": [1280, 720],
                "profile": "High",
                "level": "3.1",
                "video_quality": f"CRF {args.crf}, maxrate {args.max_rate}",
            },
            "optional_1080p30": {
                "directory": "data/binks_1080p/",
                "max_resolution": [1920, 1080],
                "profile": "High",
                "level": "4.1",
                "video_quality": "CRF 18, maxrate 12M",
                "qualification": "candidate only; decoder performance on the target game runtime is not yet validated",
            },
            "frame_rate": 30,
            "audio_codec": "AAC-LC",
            "audio_sample_rate": 48000,
            "audio_channels": 2,
            "audio_bitrate": args.audio_rate,
            "upscaling": "disabled; small source animations remain at native pixel dimensions",
            "aspect_ratio": "preserved",
        },
        "source_file_count": 0,
        "source_total_bytes": 0,
        "runtime_file_count": 0,
        "runtime_total_bytes": 0,
        "high_resolution_file_count": 0,
        "high_resolution_total_bytes": 0,
        "high_resolution_source_candidates": 0,
        "high_resolution_resolution_counts": {},
        "resolution_counts": {},
        "audio_file_count": 0,
        "files": [],
        "high_resolution_files": [],
        "original_bik_name_matches": 0,
        "additional_webm_variants": 0,
        "errors": [],
    }
    try:
        root = args.root.resolve(strict=True)
        output_root = args.output_dir.resolve()
        if output_root.exists() and any(output_root.iterdir()):
            raise ValueError("output directory must be fresh and empty")
        output_root.mkdir(parents=True, exist_ok=True)
        sources = sorted(
            path for path in root.rglob("*")
            if path.is_file() and path.suffix.lower() == ".webm"
        )
        report["source_file_count"] = len(sources)
        report["source_total_bytes"] = sum(path.stat().st_size for path in sources)
        if len(sources) != args.expected_count:
            raise ValueError(f"expected {args.expected_count} WebM files, found {len(sources)}")
        stems = [path.stem.casefold() for path in sources]
        duplicates = sorted(name for name, count in Counter(stems).items() if count > 1)
        if duplicates:
            raise ValueError(f"flat binks/ output would collide on stems: {duplicates[:20]}")
        name_map_path = Path(__file__).with_name("bink_original_name_map.json")
        name_map = json.loads(name_map_path.read_text(encoding="utf-8"))
        if name_map.get("file_count") != len(name_map.get("files", [])):
            raise ValueError("original BIK name map count is inconsistent")
        original_bik_names = {str(item["name"]).casefold() for item in name_map["files"]}
        if len(original_bik_names) != 95:
            raise ValueError(f"expected 95 original BIK names, got {len(original_bik_names)}")
        rows = []
        high_rows = []
        resolution_counts: dict[str, int] = {}
        high_resolution_counts: dict[str, int] = {}
        high_candidates = []
        for source in sources:
            source_probe = probe(source)
            source_video = next(
                (stream for stream in source_probe.get("streams", [])
                 if stream.get("codec_type") == "video"), {}
            )
            if (int(source_video.get("width") or 0) >= 1280
                    and int(source_video.get("height") or 0) >= 720):
                high_candidates.append(source)
        report["high_resolution_source_candidates"] = len(high_candidates)
        high_candidate_set = {str(path) for path in high_candidates}
        for index, source in enumerate(sources, 1):
            try:
                row = encode_one(
                    source, root, output_root / "data" / "binks",
                    args.crf, args.max_rate, args.audio_rate,
                    1280, 720, "3.1", "720p30_fallback", args.preset,
                    original_bik_names
                )
                rows.append(row)
                key = f"{row['runtime_resolution'][0]}x{row['runtime_resolution'][1]}"
                resolution_counts[key] = resolution_counts.get(key, 0) + 1
                if row["runtime_audio_codec"]:
                    report["audio_file_count"] += 1

                if str(source) in high_candidate_set:
                    high = encode_one(
                        source, root, output_root / "data" / "binks_1080p",
                        18, "12M", args.audio_rate,
                        1920, 1080, "4.1", "1080p30_optional", args.preset,
                        original_bik_names
                    )
                    high_rows.append(high)
                    high_key = f"{high['runtime_resolution'][0]}x{high['runtime_resolution'][1]}"
                    high_resolution_counts[high_key] = high_resolution_counts.get(high_key, 0) + 1
            except (OSError, RuntimeError, subprocess.TimeoutExpired,
                    subprocess.CalledProcessError, ValueError, json.JSONDecodeError) as error:
                report["errors"].append({
                    "index": index,
                    "source": source.relative_to(root).as_posix(),
                    "error": str(error),
                })
        report["files"] = rows
        report["original_bik_name_matches"] = sum(1 for row in rows if row["original_bik_name_match"])
        report["additional_webm_variants"] = len(rows) - report["original_bik_name_matches"]
        report["runtime_file_count"] = len(rows)
        report["runtime_total_bytes"] = sum(row["runtime_bytes"] for row in rows)
        report["high_resolution_files"] = high_rows
        report["high_resolution_file_count"] = len(high_rows)
        report["high_resolution_total_bytes"] = sum(row["runtime_bytes"] for row in high_rows)
        report["resolution_counts"] = dict(sorted(resolution_counts.items()))
        report["high_resolution_resolution_counts"] = dict(sorted(high_resolution_counts.items()))

        output_root.mkdir(parents=True, exist_ok=True)
        high_stems = {Path(row["source"]).stem.casefold() for row in high_rows}
        replacement_map = {
            "schema_version": 1,
            "legacy_directory": "binks/",
            "runtime_directory": "data/binks/",
            "matched_original_bik_count": report["original_bik_name_matches"],
            "additional_webm_variant_count": report["additional_webm_variants"],
            "entries": [
                {
                    "source_webm": row["source"],
                    "legacy_bik_path": row["legacy_bik_path"],
                    "runtime_mp4_path": row["runtime_file"],
                    "runtime_1080p_mp4_path": (
                        f"data/binks_1080p/{Path(row['source']).stem}.mp4"
                        if Path(row["source"]).stem.casefold() in high_stems
                        else None
                    ),
                }
                for row in rows
            ],
        }
        (output_root / "BINK_REPLACEMENT_MAP.json").write_text(
            json.dumps(replacement_map, indent=2, sort_keys=True) + "\n",
            encoding="utf-8"
        )
        manifest_path = output_root / "VIDEO_RUNTIME_MANIFEST.json"
        manifest_path.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n",
                                 encoding="utf-8")
        readme = (
            "STRONGHOLD XBOX 360 — VIDEO RUNTIME CANDIDATE\n"
            "==============================================\n\n"
            "Contents: flat data/binks/*.mp4 (primary fallback) and data/binks_1080p/*.mp4 (optional high tier).\n"
            "BINK_REPLACEMENT_MAP.json maps legacy binks/<stem>.bik names to MP4 paths by filename stem.\n"
            "Primary: H.264/AVC High@L3.1, 8-bit yuv420p, 30 fps, max 1280x720, CRF 18, 6 Mbps.\n"
            "Optional high tier: H.264/AVC High@L4.1, 8-bit yuv420p, 30 fps, max 1920x1080, CRF 18, 12 Mbps.\n"
            "Audio: AAC-LC, stereo, 48 kHz, 160 kbps where the source has audio.\n"
            "Scaling: Lanczos downscale only; no source is enlarged; aspect ratio is preserved.\n\n"
            "The original WebM source masters remain unchanged. 720p30 is the conservative\n"
            "runtime candidate for the current 720p renderer. The separate 1080p30 tier is\n"
            "optional and must not be enabled until in-game decoder performance is validated.\n"
            "A native decoder, audio output path, frame pacing, and physical RGH/JTAG tests\n"
            "must still be integrated and validated before the game can play these files.\n"
        )
        (output_root / "README.txt").write_text(readme, encoding="utf-8")
        report["status"] = "PASS" if (
            len(rows) == len(sources)
            and len(high_rows) == len(high_candidates)
            and not report["errors"]
            and all(row["decode_smoke"] == "PASS" for row in rows + high_rows)
        ) else "FAIL"
        manifest_path.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n",
                                 encoding="utf-8")
    except (OSError, ValueError, subprocess.CalledProcessError,
            subprocess.TimeoutExpired, json.JSONDecodeError) as error:
        report["errors"].append({"error": str(error)})

    print(json.dumps({key: report[key] for key in (
        "status", "source_file_count", "source_total_bytes",
        "runtime_file_count", "runtime_total_bytes", "resolution_counts",
        "high_resolution_file_count", "high_resolution_total_bytes",
        "high_resolution_source_candidates", "high_resolution_resolution_counts",
        "audio_file_count", "original_bik_name_matches",
        "additional_webm_variants", "errors"
    )}, sort_keys=True))
    return 0 if report["status"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())
