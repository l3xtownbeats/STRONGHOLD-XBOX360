#!/usr/bin/env python3
"""Validate real Xenia Canary frame-profile records from an executed Stronghold XEX."""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
from pathlib import Path

ANSI = re.compile(r"\x1b\[[0-?]*[ -/]*[@-~]")
FRAME = re.compile(
    r"PERF_FRAME_WINDOW\s+frames=(\d+)\s+elapsed_us=(\d+)\s+"
    r"fps_milli=(\d+)\s+avg_frame_us=(\d+)\s+"
    r"max_frame_us=(\d+)\s+freezes_gt_50ms=(\d+)"
)


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def parse_windows(log_text: str) -> list[dict[str, int]]:
    clean = ANSI.sub("", log_text)
    windows: list[dict[str, int]] = []
    for match in FRAME.finditer(clean):
        frames, elapsed, fps, average, maximum, freezes = map(int, match.groups())
        windows.append({
            "frames": frames,
            "elapsed_us": elapsed,
            "fps_milli": fps,
            "average_frame_us": average,
            "max_frame_us": maximum,
            "freezes_gt_50ms": freezes,
        })
    return windows


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log", type=Path, required=True)
    parser.add_argument("--xex", type=Path, required=True)
    parser.add_argument("--xenia-revision", required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--min-windows", type=int, default=3)
    parser.add_argument("--min-fps-milli", type=int, default=30000)
    parser.add_argument("--max-freezes", type=int, default=0)
    args = parser.parse_args()

    try:
        if not re.fullmatch(r"[0-9a-f]{7,40}", args.xenia_revision):
            raise ValueError("Xenia revision must be a pinned hexadecimal commit/tag")
        if args.min_windows <= 0 or args.min_fps_milli < 0 or args.max_freezes < 0:
            raise ValueError("invalid profile acceptance thresholds")
        log_text = args.log.read_text(encoding="utf-8", errors="replace")
        if not args.xex.is_file() or args.xex.stat().st_size == 0:
            raise ValueError("XEX input is missing or empty")
        windows = parse_windows(log_text)
        if len(windows) < args.min_windows:
            raise ValueError(
                f"only {len(windows)} PERF_FRAME_WINDOW records; "
                f"required {args.min_windows}; Xenia log has no valid sustained profile"
            )
        for index, window in enumerate(windows, 1):
            if window["frames"] <= 0 or window["elapsed_us"] < 1_000_000:
                raise ValueError(f"window {index} is incomplete or shorter than one second")
            if window["fps_milli"] < args.min_fps_milli:
                raise ValueError(
                    f"window {index} FPS {window['fps_milli'] / 1000:.3f} "
                    f"is below {args.min_fps_milli / 1000:.3f}"
                )
            if window["freezes_gt_50ms"] > args.max_freezes:
                raise ValueError(
                    f"window {index} contains {window['freezes_gt_50ms']} "
                    "frame(s) above the 50ms freeze threshold"
                )
        if re.search(r"STRONGHOLD\s+FATAL\b|STRONGHOLD\s+CRASH\b", log_text, re.IGNORECASE):
            raise ValueError("Stronghold runtime reported a fatal fault/crash in Xenia log")

        fps_values = [item["fps_milli"] for item in windows]
        report = {
            "schema": 1,
            "status": "PASS",
            "emulator": "xenia-canary",
            "xenia_revision": args.xenia_revision,
            "xex": str(args.xex),
            "xex_bytes": args.xex.stat().st_size,
            "xex_sha256": sha256_file(args.xex),
            "windows": windows,
            "window_count": len(windows),
            "minimum_fps_milli": min(fps_values),
            "maximum_frame_us": max(item["max_frame_us"] for item in windows),
            "total_freezes_gt_50ms": sum(item["freezes_gt_50ms"] for item in windows),
            "acceptance": {
                "minimum_windows": args.min_windows,
                "minimum_fps_milli": args.min_fps_milli,
                "maximum_freezes_per_window": args.max_freezes,
            },
        }
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    except (OSError, UnicodeDecodeError, ValueError, json.JSONDecodeError) as error:
        print(f"XENIA_PROFILE_FAIL: {error}", file=sys.stderr)
        return 1

    print(
        f"XENIA_PROFILE_PASS revision={args.xenia_revision} windows={len(windows)} "
        f"min_fps={min(fps_values) / 1000:.3f} "
        f"max_frame_us={report['maximum_frame_us']} "
        f"freezes_gt_50ms={report['total_freezes_gt_50ms']} "
        f"xex_sha256={report['xex_sha256']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
