#!/usr/bin/env python3
"""Run the bounded C MAP probe over a complete, source-labelled corpus."""
from __future__ import annotations

import argparse
import concurrent.futures
import hashlib
import json
import os
import sqlite3
import subprocess
import sys
from pathlib import Path
from typing import Any

CHUNK_BYTES = 1024 * 1024
EXPECTED_COUNTS = {"original63": 63, "ed115": 115, "ed_archive173": 173}


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        while True:
            chunk = stream.read(CHUNK_BYTES)
            if not chunk:
                break
            digest.update(chunk)
    return digest.hexdigest()


def discover_maps(root: Path) -> list[Path]:
    if not root.is_dir():
        raise ValueError(f"MAP root is not a directory: {root}")
    return sorted(
        path for path in root.rglob("*.map")
        if path.is_file() and not path.name.startswith("._")
    )


def open_cache(path: Path) -> sqlite3.Connection:
    path.parent.mkdir(parents=True, exist_ok=True)
    connection = sqlite3.connect(path, timeout=30)
    connection.execute("PRAGMA journal_mode=WAL")
    connection.execute("PRAGMA synchronous=NORMAL")
    connection.execute(
        """
        CREATE TABLE IF NOT EXISTS probe_cache (
            source_set TEXT NOT NULL,
            probe_sha256 TEXT NOT NULL,
            map_sha256 TEXT NOT NULL,
            result_json TEXT NOT NULL,
            PRIMARY KEY (source_set, probe_sha256, map_sha256)
        )
        """
    )
    connection.commit()
    return connection


def validate_probe_result(
    result: Any, map_path: Path, expected_sha256: str,
) -> dict[str, Any]:
    if not isinstance(result, dict) or not isinstance(result.get("sections"), dict):
        raise RuntimeError("probe JSON schema is missing the sections object")
    if result.get("file") != str(map_path):
        raise RuntimeError("probe JSON file path does not match the input MAP")
    if result.get("file_bytes") != map_path.stat().st_size:
        raise RuntimeError("probe-reported MAP byte size does not match the input")
    expected_ids = {"1001", "1002", "1003", "1004", "1005", "1006", "1007",
                    "1036", "1037", "1045", "1014", "1091"}
    sections = result["sections"]
    if set(sections) != expected_ids:
        raise RuntimeError("probe section inventory does not match the expected REV.86 profile")
    for section_id, section in sections.items():
        if not isinstance(section, dict) or not isinstance(section.get("present"), bool):
            raise RuntimeError(f"section {section_id} has an invalid presence record")
        if not section["present"]:
            continue
        if section.get("decode_ok") is not True:
            raise RuntimeError(f"section {section_id} failed bounded decode/shape validation")
        compression = section.get("compression")
        if compression == 0:
            if section.get("crc_applicable") is not False or section.get("crc_ok") is not None:
                raise RuntimeError(f"raw section {section_id} reports a non-applicable CRC as a result")
        elif compression == 1:
            if section.get("crc_applicable") is not True or section.get("crc_ok") is not True:
                raise RuntimeError(f"compressed section {section_id} lacks a verified CRC")
        else:
            raise RuntimeError(f"section {section_id} has unsupported compression={compression}")
    actual_sha256 = sha256_file(map_path)
    if actual_sha256 != expected_sha256:
        raise RuntimeError("input MAP changed while the probe was running")
    return result


class ProbeFailure(RuntimeError):
    def __init__(self, message: str, diagnostic: dict[str, Any]):
        super().__init__(message)
        self.diagnostic = diagnostic


def diagnostic_path(root: Path, source_set: str, maps_root: Path, map_path: Path) -> Path:
    relative = map_path.relative_to(maps_root)
    return root / source_set / relative.parent / f"{relative.name}.diagnostic.json"


def execute_probe(
    probe: Path, map_path: Path, timeout: int, expected_sha256: str,
) -> dict[str, Any]:
    try:
        completed = subprocess.run(
            [str(probe), str(map_path)],
            capture_output=True,
            text=True,
            timeout=timeout,
            check=False,
        )
    except subprocess.TimeoutExpired as error:
        diagnostic = {
            "file": str(map_path), "map_sha256": expected_sha256,
            "timeout_seconds": timeout, "timed_out": True,
            "stdout": (error.stdout or "").decode("utf-8", "replace")
                if isinstance(error.stdout, bytes) else (error.stdout or ""),
            "stderr": (error.stderr or "").decode("utf-8", "replace")
                if isinstance(error.stderr, bytes) else (error.stderr or ""),
        }
        raise ProbeFailure(f"probe timeout after {timeout}s", diagnostic) from error

    diagnostic: dict[str, Any] = {
        "file": str(map_path), "map_sha256": expected_sha256,
        "returncode": completed.returncode,
        "stdout": completed.stdout, "stderr": completed.stderr,
    }
    try:
        result = json.loads(completed.stdout)
    except json.JSONDecodeError as error:
        diagnostic["json_error"] = str(error)
        raise ProbeFailure(
            f"probe exit={completed.returncode} without valid JSON",
            diagnostic,
        ) from error

    diagnostic["probe_json"] = result
    sections = result.get("sections", {}) if isinstance(result, dict) else {}
    invalid_sections = {
        section_id: {
            "present": section.get("present"),
            "decode_ok": section.get("decode_ok"),
            "compression": section.get("compression"),
            "decoded_bytes": section.get("decoded_bytes"),
            "crc_ok": section.get("crc_ok"),
            "expected_size_ok": section.get("expected_size_ok"),
            "reason": section.get("reason"),
            "stats": section.get("stats"),
        }
        for section_id, section in sections.items()
        if isinstance(section, dict)
        and section.get("present")
        and section.get("decode_ok") is not True
    }
    diagnostic["invalid_sections"] = invalid_sections
    diagnostic["height_relation"] = (
        result.get("height_relation") if isinstance(result, dict) else None
    )

    if completed.returncode != 0:
        raise ProbeFailure(
            f"probe exit={completed.returncode}; invalid_sections="
            f"{json.dumps(invalid_sections, sort_keys=True)}; height_relation="
            f"{json.dumps(diagnostic['height_relation'], sort_keys=True)}",
            diagnostic,
        )
    try:
        validated = validate_probe_result(result, map_path, expected_sha256)
    except Exception as error:
        diagnostic["validation_error"] = str(error)
        raise ProbeFailure(str(error), diagnostic) from error
    diagnostic["validation"] = "PASS"
    return validated

def write_report(path: Path, report: dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(f".{path.name}.tmp-{os.getpid()}")
    temporary.write_text(
        json.dumps(report, indent=2, sort_keys=True) + "\n",
        encoding="utf-8",
    )
    os.replace(temporary, path)


def summarize_opaque_sections(results: list[dict[str, Any]]) -> dict[str, Any]:
    """Summarize measured 1014/1091 byte lengths without assigning semantics."""
    profiles: dict[str, Any] = {}
    for section_id in ("1014", "1091"):
        lengths: list[int] = []
        per_map: list[dict[str, Any]] = []
        for item in results:
            section = item["probe"]["sections"][section_id]
            if not section.get("present"):
                per_map.append({"path": item["path"], "present": False})
                continue
            size = section.get("decoded_bytes")
            if not isinstance(size, int) or size <= 0:
                raise RuntimeError(f"section {section_id} has no positive decoded byte count")
            lengths.append(size)
            per_map.append({
                "path": item["path"],
                "present": True,
                "decoded_bytes": size,
                "compression": section["compression"],
            })
        distinct = sorted(set(lengths))
        profile: dict[str, Any] = {
            "present_maps": len(lengths),
            "distinct_decoded_sizes": distinct,
            "size_frequency": {str(size): lengths.count(size) for size in distinct},
            "per_map": per_map,
        }
        if section_id == "1014":
            profile["candidate_stride_bytes"] = 156
            profile["all_present_sizes_divisible_by_156"] = bool(lengths) and all(
                size % 156 == 0 for size in lengths
            )
            profile["candidate_record_counts"] = sorted({
                size // 156 for size in lengths if size % 156 == 0
            })
            profile["interpretation"] = "size arithmetic only; record layout and semantics unproven"
        else:
            profile["interpretation"] = "opaque byte lengths only; no structure inferred"
        profiles[section_id] = profile
    return profiles


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--maps", type=Path, required=True)
    parser.add_argument("--probe", type=Path, required=True)
    parser.add_argument(
        "--source-set", choices=("original63", "ed115", "ed_archive173"), required=True,
        help="Keep original63, private ed115, and public ED archive aliases separate.",
    )
    parser.add_argument("--jobs", type=int, default=max(1, min(8, os.cpu_count() or 1)))
    parser.add_argument("--timeout", type=int, default=30)
    parser.add_argument("--cache", type=Path, default=Path(".map-corpus-probe-cache.sqlite3"))
    parser.add_argument("--report", type=Path, default=Path("map-corpus-probe-report.json"))
    parser.add_argument("--diagnostics-dir", type=Path, default=Path("map-corpus-diagnostics"),
                        help="Write one complete JSON diagnostic per input MAP, including failed probes.")
    args = parser.parse_args()

    try:
        maps_root = args.maps.resolve(strict=True)
        probe = args.probe.resolve(strict=True)
        if not probe.is_file() or not os.access(probe, os.X_OK):
            raise ValueError(f"probe must be an executable file: {probe}")
        if args.jobs < 1 or args.timeout < 1:
            raise ValueError("--jobs and --timeout must be positive")
        maps = discover_maps(maps_root)
        expected = EXPECTED_COUNTS[args.source_set]
        if len(maps) != expected:
            raise ValueError(
                f"{args.source_set} requires exactly {expected} MAP files; found {len(maps)}"
            )
        if not maps:
            raise ValueError("no MAP files discovered")
        probe_sha = sha256_file(probe)

        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as executor:
            map_hashes = list(executor.map(sha256_file, maps))

        by_hash: dict[str, list[Path]] = {}
        for path, digest in zip(maps, map_hashes):
            by_hash.setdefault(digest, []).append(path)

        results_by_path: dict[str, dict[str, Any]] = {}
        failures: list[dict[str, str]] = []
        cache_hits = 0
        deduplicated_paths = 0
        executed_unique = 0

        connection = open_cache(args.cache)
        try:
            pending: dict[concurrent.futures.Future[dict[str, Any]], tuple[str, list[Path]]] = {}
            with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as executor:
                for map_sha, paths in by_hash.items():
                    cached = connection.execute(
                        """
                        SELECT result_json FROM probe_cache
                        WHERE source_set = ? AND probe_sha256 = ? AND map_sha256 = ?
                        """,
                        (args.source_set, probe_sha, map_sha),
                    ).fetchone()
                    if cached is not None:
                        parsed = json.loads(cached[0])
                        if not isinstance(parsed, dict) or not isinstance(parsed.get("file"), str) or not parsed["file"]:
                            raise RuntimeError("probe JSON file path does not match the input MAP")
                        if parsed.get("file_bytes") != paths[0].stat().st_size:
                            raise RuntimeError("probe-reported MAP byte size does not match the input")
                        cache_hits += 1
                        origin = "sha256_cache"
                        for path in paths:
                            result = dict(parsed)
                            result["file"] = str(path)
                            validate_probe_result(result, path, map_sha)
                            diagnostic = {
                                "file": str(path), "map_sha256": map_sha,
                                "origin": origin, "returncode": 0,
                                "validation": "PASS", "probe_json": result,
                            }
                            write_report(
                                diagnostic_path(args.diagnostics_dir, args.source_set, maps_root, path),
                                diagnostic,
                            )
                            results_by_path[path.relative_to(maps_root).as_posix()] = {
                                "map_sha256": map_sha,
                                "origin": origin,
                                "probe": result,
                            }
                        deduplicated_paths += max(0, len(paths) - 1)
                    else:
                        future = executor.submit(execute_probe, probe, paths[0], args.timeout, map_sha)
                        pending[future] = (map_sha, paths)

                for future in concurrent.futures.as_completed(pending):
                    map_sha, paths = pending[future]
                    try:
                        parsed = future.result()
                    except Exception as error:  # noqa: BLE001 - preserve per-map failure evidence
                        diagnostic = (
                            error.diagnostic if isinstance(error, ProbeFailure) else {
                                "map_sha256": map_sha, "error_type": type(error).__name__,
                                "error": str(error),
                            }
                        )
                        for path in paths:
                            per_map_diagnostic = dict(diagnostic)
                            per_map_diagnostic["file"] = str(path)
                            per_map_diagnostic["origin"] = "executed"
                            diag_path = diagnostic_path(
                                args.diagnostics_dir, args.source_set, maps_root, path
                            )
                            write_report(diag_path, per_map_diagnostic)
                            failures.append({
                                "path": path.relative_to(maps_root).as_posix(),
                                "map_sha256": map_sha,
                                "error": str(error),
                                "diagnostic_json": str(diag_path),
                                "invalid_sections": json.dumps(
                                    diagnostic.get("invalid_sections", {}),
                                    sort_keys=True,
                                ),
                            })
                        continue

                    success_diagnostic = {
                        "file": str(paths[0]), "map_sha256": map_sha,
                        "origin": "executed", "returncode": 0,
                        "validation": "PASS", "probe_json": parsed,
                    }
                    for path in paths:
                        per_map_diagnostic = dict(success_diagnostic)
                        per_map_diagnostic["file"] = str(path)
                        write_report(
                            diagnostic_path(args.diagnostics_dir, args.source_set, maps_root, path),
                            per_map_diagnostic,
                        )

                    executed_unique += 1
                    connection.execute(
                        """
                        INSERT OR REPLACE INTO probe_cache
                        (source_set, probe_sha256, map_sha256, result_json)
                        VALUES (?, ?, ?, ?)
                        """,
                        (
                            args.source_set,
                            probe_sha,
                            map_sha,
                            json.dumps(parsed, sort_keys=True, separators=(",", ":")),
                        ),
                    )
                    connection.commit()
                    for index, path in enumerate(paths):
                        result = dict(parsed)
                        result["file"] = str(path)
                        results_by_path[path.relative_to(maps_root).as_posix()] = {
                            "map_sha256": map_sha,
                            "origin": "executed" if index == 0 else "same_sha256_batch",
                            "probe": result,
                        }
                    deduplicated_paths += max(0, len(paths) - 1)
        finally:
            connection.close()

        if sha256_file(probe) != probe_sha:
            raise RuntimeError("probe executable changed while the corpus run was in progress")

        ordered_results = [
            {"path": path, **results_by_path[path]}
            for path in sorted(results_by_path)
        ]
        report = {
            "schema_version": 1,
            "source_set": args.source_set,
            "maps_root": str(maps_root),
            "expected_map_count": expected,
            "map_count": len(maps),
            "probe_sha256": probe_sha,
            "cache_hits_unique": cache_hits,
            "executed_unique": executed_unique,
            "deduplicated_paths": deduplicated_paths,
            "failed_files": len(failures),
            "failures": sorted(failures, key=lambda item: item["path"]),
            "results": ordered_results,
            "opaque_section_profiles": summarize_opaque_sections(ordered_results),
        }
        write_report(args.report, report)
        print(
            "MAP_CORPUS_PROBE "
            f"source_set={args.source_set} maps={len(maps)} "
            f"cache_hits={cache_hits} executed_unique={executed_unique} "
            f"deduplicated={deduplicated_paths} failures={len(failures)} "
            f"report={args.report}"
        )
        return 1 if failures or len(results_by_path) != len(maps) else 0
    except (OSError, ValueError, RuntimeError, sqlite3.Error) as error:
        print(f"MAP_CORPUS_PROBE_FAIL: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
