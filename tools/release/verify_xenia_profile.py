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
    r"(?:p95_frame_us=\d+\s+p99_frame_us=\d+\s+)?"
    r"max_frame_us=(\d+)\s+freezes_gt_50ms=(\d+)"
)

PROFILE_MODE = re.compile(
    r"XENIA_PROFILE_MODE=OFFSCREEN_XENOS\s+width=(\d+)\s+height=(\d+)\s+display=none"
)
PROFILE_FIXTURE = re.compile(
    r"XENIA_PROFILE_FIXTURE=(GENERATED_DIAGNOSTIC_ONLY|ORIGINAL_MAP_PREVIEW)\s+status=READY"
)
PROFILE_RENDERER = re.compile(r"XENIA_PROFILE_RENDERER=TEXTURED_QUAD_READY")
MAP_PREVIEW_CRC = re.compile(r"map: preview .* CRC valid")
MAP_MESH_DRAW = re.compile(r"XENIA_PROFILE_STAGE=MAP_MESH_DRAW_COMPLETE")
GPU_FENCE_STOP = re.compile(
    r"XENIA_PROFILE_STOP_REASON=GPU_FENCE_TIMEOUT_AFTER_WINDOWS\s+windows=(\d+)\s+status=0x[0-9A-Fa-f]{8}"
)
GPU_FENCE_PENDING_EXIT = re.compile(
    r"XENIA_PROFILE_GPU_FENCE_PENDING_AT_EXIT\s+windows=(\d+)"
)

MEMORY = re.compile(
    r"PERF_MEMORY_SAMPLE\s+phase=(start|periodic)\s+"
    r"title_physical_bytes=(\d+)\s+title_heap_bytes=(\d+)\s+"
    r"xenos_texture_bytes=(\d+)\s+xenos_texture_peak_bytes=(\d+)\s+"
    r"texture_budget_bytes=(\d+)"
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


def parse_memory_samples(log_text: str) -> list[dict[str, int | str]]:
    clean = ANSI.sub("", log_text)
    samples: list[dict[str, int | str]] = []
    for match in MEMORY.finditer(clean):
        phase, physical, heap, used, peak, budget = match.groups()
        samples.append({
            "phase": phase,
            "title_physical_bytes": int(physical),
            "title_heap_bytes": int(heap),
            "xenos_texture_bytes": int(used),
            "xenos_texture_peak_bytes": int(peak),
            "texture_budget_bytes": int(budget),
        })
    return samples


def validate_memory_samples(
    log_text: str,
    samples: list[dict[str, int | str]],
    max_heap_bytes: int,
    max_texture_bytes: int,
    max_physical_growth_bytes: int,
    max_heap_growth_bytes: int,
) -> dict[str, int]:
    if "PERF_MEMORY_QUERY_FAIL" in ANSI.sub("", log_text):
        raise ValueError("one or more title memory queries failed")
    if len(samples) < 2:
        raise ValueError(
            f"only {len(samples)} PERF_MEMORY_SAMPLE records; "
            "startup baseline and at least one periodic sample are required"
        )
    starts = [item for item in samples if item["phase"] == "start"]
    if len(starts) != 1 or samples[0]["phase"] != "start":
        raise ValueError("memory telemetry must begin with exactly one phase=start baseline")

    for index, sample in enumerate(samples, 1):
        physical = int(sample["title_physical_bytes"])
        heap = int(sample["title_heap_bytes"])
        used = int(sample["xenos_texture_bytes"])
        peak = int(sample["xenos_texture_peak_bytes"])
        budget = int(sample["texture_budget_bytes"])
        if budget != max_texture_bytes:
            raise ValueError(
                f"memory sample {index} texture budget {budget} does not match "
                f"the required {max_texture_bytes} bytes"
            )
        if heap > max_heap_bytes:
            raise ValueError(
                f"memory sample {index} title heap {heap} exceeds {max_heap_bytes} bytes"
            )
        if used > peak:
            raise ValueError(
                f"memory sample {index} live Xenos texture bytes {used} exceed high-water {peak}"
            )
        if peak > budget:
            raise ValueError(
                f"memory sample {index} Xenos texture peak {peak} exceeds {budget} bytes"
            )
        if physical < 0 or heap < 0:
            raise ValueError(f"memory sample {index} contains a negative counter")

    baseline = samples[0]
    physical_growth = max(
        int(item["title_physical_bytes"]) - int(baseline["title_physical_bytes"])
        for item in samples
    )
    heap_growth = max(
        int(item["title_heap_bytes"]) - int(baseline["title_heap_bytes"])
        for item in samples
    )
    physical_growth = max(0, physical_growth)
    heap_growth = max(0, heap_growth)
    if physical_growth > max_physical_growth_bytes:
        raise ValueError(
            f"title physical memory grew by {physical_growth} bytes "
            f"(limit {max_physical_growth_bytes})"
        )
    if heap_growth > max_heap_growth_bytes:
        raise ValueError(
            f"title heap grew by {heap_growth} bytes (limit {max_heap_growth_bytes})"
        )

    return {
        "peak_title_physical_bytes": max(int(item["title_physical_bytes"]) for item in samples),
        "peak_title_heap_bytes": max(int(item["title_heap_bytes"]) for item in samples),
        "peak_xenos_texture_bytes": max(int(item["xenos_texture_peak_bytes"]) for item in samples),
        "maximum_physical_growth_bytes": physical_growth,
        "maximum_heap_growth_bytes": heap_growth,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log", type=Path, required=True)
    parser.add_argument("--xex", type=Path, required=True)
    parser.add_argument("--xenia-revision", required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--min-windows", type=int, default=3)
    parser.add_argument("--min-fps-milli", type=int, default=30000)
    parser.add_argument("--max-freezes", type=int, default=0)
    parser.add_argument("--max-heap-bytes", type=int, default=128 * 1024 * 1024)
    parser.add_argument("--max-texture-bytes", type=int, default=96 * 1024 * 1024)
    parser.add_argument("--max-physical-growth-bytes", type=int, default=0)
    parser.add_argument("--max-heap-growth-bytes", type=int, default=0)
    parser.add_argument(
        "--require-original-map", action="store_true",
        help="reject the diagnostic checkerboard fallback; require a CRC-valid original MAP preview draw",
    )
    args = parser.parse_args()

    try:
        if not re.fullmatch(r"[0-9a-f]{7,40}", args.xenia_revision):
            raise ValueError("Xenia revision must be a pinned hexadecimal commit/tag")
        if (args.min_windows <= 0 or args.min_fps_milli < 0 or args.max_freezes < 0 or
                args.max_heap_bytes <= 0 or args.max_texture_bytes <= 0 or
                args.max_physical_growth_bytes < 0 or args.max_heap_growth_bytes < 0):
            raise ValueError("invalid profile acceptance thresholds")
        log_text = args.log.read_text(encoding="utf-8", errors="replace")
        if not args.xex.is_file() or args.xex.stat().st_size == 0:
            raise ValueError("XEX input is missing or empty")
        windows = parse_windows(log_text)
        clean_log = ANSI.sub("", log_text)
        fence_stop = GPU_FENCE_STOP.search(clean_log)
        fence_exit = GPU_FENCE_PENDING_EXIT.search(clean_log)
        gpu_fence_pending = fence_stop is not None or fence_exit is not None
        gpu_fence_windows = (
            int(fence_stop.group(1)) if fence_stop is not None
            else (int(fence_exit.group(1)) if fence_exit is not None else 0)
        )
        # Diagnose a short fence-stopped run before the generic frame-window
        # minimum so the failure reports the actual GPU-queue acceptance gate.
        if gpu_fence_pending and gpu_fence_windows < args.min_windows:
            raise ValueError(
                f"GPU fence was left pending after only {gpu_fence_windows} "
                f"windows; at least {args.min_windows} are required"
            )
        if len(windows) < args.min_windows:
            raise ValueError(
                f"only {len(windows)} PERF_FRAME_WINDOW records; "
                f"required {args.min_windows}; Xenia log has no valid sustained profile"
            )
        mode_match = PROFILE_MODE.search(clean_log)
        if mode_match is None or tuple(map(int, mode_match.groups())) != (1280, 720):
            raise ValueError("missing or invalid OFFSCREEN_XENOS 1280x720 profile mode marker")
        fixture_match = PROFILE_FIXTURE.search(clean_log)
        if fixture_match is None:
            raise ValueError("neither original MAP preview nor diagnostic fixture was uploaded")
        fixture_kind = fixture_match.group(1)
        if fixture_kind == "ORIGINAL_MAP_PREVIEW":
            if MAP_PREVIEW_CRC.search(clean_log) is None:
                raise ValueError("original MAP preview did not report a valid CRC")
            if MAP_MESH_DRAW.search(clean_log) is None:
                raise ValueError("original MAP preview diamond mesh was not submitted")
        elif args.require_original_map:
            raise ValueError("original MAP required, but only diagnostic checkerboard was uploaded")
        if PROFILE_RENDERER.search(clean_log) is None:
            raise ValueError("shared Xenos textured-quad renderer did not initialise")
        memory_samples = parse_memory_samples(log_text)
        memory_metrics = validate_memory_samples(
            log_text, memory_samples,
            args.max_heap_bytes, args.max_texture_bytes,
            args.max_physical_growth_bytes, args.max_heap_growth_bytes,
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

        if gpu_fence_pending:
            if "XENIA_PROFILE_GPU_RESOURCES_RETAINED_UNTIL_TITLE_EXIT" not in clean_log:
                raise ValueError(
                    "Xenia GPU fence is pending but the runtime did not retain queued GPU resources"
                )
        fps_values = [item["fps_milli"] for item in windows]
        acceptance_scope = (
            "diagnostic_only_gpu_fence_pending" if gpu_fence_pending
            else (
                "original_map_preview" if fixture_kind == "ORIGINAL_MAP_PREVIEW"
                else "diagnostic_only"
            )
        )
        report = {
            "schema": 1,
            "status": "PASS" if acceptance_scope == "original_map_preview" else "DIAGNOSTIC_PASS",
            "acceptance_scope": acceptance_scope,
            "emulator": "xenia-canary",
            "xenia_revision": args.xenia_revision,
            "render_mode": "offscreen_xenos",
            "render_width": 1280,
            "render_height": 720,
            "display_output": "none",
            "profile_fixture": (
                "original_map_preview" if fixture_kind == "ORIGINAL_MAP_PREVIEW"
                else "generated_diagnostic_only_checkerboard"
            ),
            "gpu_fence_pending_at_exit": gpu_fence_pending,
            "gpu_fence_pending_after_windows": gpu_fence_windows,
            "renderer": "shared_tgx_textured_quad",
            "xex": str(args.xex),
            "xex_bytes": args.xex.stat().st_size,
            "xex_sha256": sha256_file(args.xex),
            "windows": windows,
            "window_count": len(windows),
            "minimum_fps_milli": min(fps_values),
            "maximum_frame_us": max(item["max_frame_us"] for item in windows),
            "total_freezes_gt_50ms": sum(item["freezes_gt_50ms"] for item in windows),
            "memory_samples": memory_samples,
            "memory_sample_count": len(memory_samples),
            **memory_metrics,
            "acceptance": {
                "minimum_windows": args.min_windows,
                "minimum_fps_milli": args.min_fps_milli,
                "maximum_freezes_per_window": args.max_freezes,
                "maximum_title_heap_bytes": args.max_heap_bytes,
                "maximum_xenos_texture_bytes": args.max_texture_bytes,
                "maximum_physical_growth_bytes": args.max_physical_growth_bytes,
                "maximum_heap_growth_bytes": args.max_heap_growth_bytes,
            },
        }
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    except (OSError, UnicodeDecodeError, ValueError, json.JSONDecodeError) as error:
        print(f"XENIA_PROFILE_FAIL: {error}", file=sys.stderr)
        return 1

    marker = (
        "XENIA_PROFILE_PASS" if report["acceptance_scope"] == "original_map_preview"
        else "XENIA_DIAGNOSTIC_PASS"
    )
    print(
        f"{marker} scope={report['acceptance_scope']} revision={args.xenia_revision} windows={len(windows)} "
        f"min_fps={min(fps_values) / 1000:.3f} "
        f"max_frame_us={report['maximum_frame_us']} "
        f"freezes_gt_50ms={report['total_freezes_gt_50ms']} "
        f"memory_samples={len(memory_samples)} "
        f"heap_peak_bytes={memory_metrics['peak_title_heap_bytes']} "
        f"physical_growth_bytes={memory_metrics['maximum_physical_growth_bytes']} "
        f"xenos_texture_peak_bytes={memory_metrics['peak_xenos_texture_bytes']} "
        f"gpu_fence_pending={report['gpu_fence_pending_at_exit']} "
        f"xex_sha256={report['xex_sha256']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
