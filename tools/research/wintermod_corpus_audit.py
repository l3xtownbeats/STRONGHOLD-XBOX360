#!/usr/bin/env python3
"""Audit the MIT-licensed Stronghold HD Winter Mod v1.1 source corpus.

This emits metadata only; proprietary/game asset payloads are never copied into
the project tree or an Actions artifact.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import subprocess
import sys
from collections import Counter
from pathlib import Path

PINNED_COMMIT = "09c47a4a674b3d82d681e521fe81f3b9cc9d20ee"
REPOSITORY = "RazanCo/StrongholdHD-WinterMod"


class AuditError(RuntimeError):
    """A locked source tree or one of its binary containers failed validation."""


def git(root: Path, *args: str) -> str:
    result = subprocess.run(
        ["git", "-C", str(root), *args],
        check=True, capture_output=True, text=True
    )
    return result.stdout


def tree_entries(root: Path) -> dict[str, dict[str, object]]:
    raw = git(root, "ls-tree", "-r", "-l", PINNED_COMMIT, "--",
              "Backup files", "Winter mod files")
    entries: dict[str, dict[str, object]] = {}
    for line in raw.splitlines():
        left, path = line.split("\t", 1)
        fields = left.split()
        if len(fields) != 4 or fields[1] != "blob":
            raise AuditError(f"unexpected git tree record: {line}")
        mode, _, blob_sha, size_text = fields
        entries[path] = {
            "mode": mode,
            "blob_sha1": blob_sha,
            "bytes": int(size_text),
        }
    return entries


def compare_sets(entries: dict[str, dict[str, object]]) -> dict[str, object]:
    backup = {
        path[len("Backup files/"):].lower(): meta
        for path, meta in entries.items() if path.startswith("Backup files/")
    }
    winter = {
        path[len("Winter mod files/"):].lower(): meta
        for path, meta in entries.items() if path.startswith("Winter mod files/")
    }
    result: dict[str, object] = {}
    for ext in ("gm1", "tgx"):
        base = {k: v for k, v in backup.items() if k.endswith("." + ext)}
        mod = {k: v for k, v in winter.items() if k.endswith("." + ext)}
        common = set(base) & set(mod)
        identical = [k for k in common if base[k]["blob_sha1"] == mod[k]["blob_sha1"]]
        changed = [k for k in common if base[k]["blob_sha1"] != mod[k]["blob_sha1"]]
        result[ext] = {
            "backup_files": len(base),
            "winter_files": len(mod),
            "common_paths": len(common),
            "identical": len(identical),
            "changed": [
                {
                    "path": k,
                    "backup_bytes": base[k]["bytes"],
                    "winter_bytes": mod[k]["bytes"],
                    "backup_git_blob_sha1": base[k]["blob_sha1"],
                    "winter_git_blob_sha1": mod[k]["blob_sha1"],
                }
                for k in sorted(changed)
            ],
            "winter_only": [
                {
                    "path": k,
                    "bytes": mod[k]["bytes"],
                    "git_blob_sha1": mod[k]["blob_sha1"],
                }
                for k in sorted(set(mod) - set(base))
            ],
        }
    return result


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def git_blob_sha1(data: bytes) -> str:
    prefix = f"blob {len(data)}\0".encode("ascii")
    return hashlib.sha1(prefix + data).hexdigest()


def inspect_source_file(source_root: Path, path: str, expected_blob_sha: str) -> dict[str, object]:
    file_path = source_root / path
    if file_path.is_symlink() or not file_path.is_file():
        raise AuditError(f"missing or unsafe source file: {path}")
    raw = file_path.read_bytes()
    actual_blob_sha = git_blob_sha1(raw)
    if actual_blob_sha != expected_blob_sha:
        raise AuditError(f"Git blob mismatch for {path}")
    result: dict[str, object] = {
        "path": path,
        "bytes": len(raw),
        "git_blob_sha1": actual_blob_sha,
        "sha256": hashlib.sha256(raw).hexdigest(),
    }

    if path.lower().endswith(".gm1"):
        if len(raw) < 88 + 5120:
            raise AuditError(f"GM1 fixed header too short: {path}")
        count = int.from_bytes(raw[12:16], "little")
        data_type = int.from_bytes(raw[20:24], "little")
        if not 1 <= count <= 2048 or not 1 <= data_type <= 7:
            raise AuditError(f"GM1 header count/type invalid: {path}")
        offsets_start = 88 + 5120
        sizes_start = offsets_start + count * 4
        headers_start = sizes_start + count * 4
        data_start = headers_start + count * 16
        if data_start > len(raw):
            raise AuditError(f"GM1 tables extend beyond file: {path}")
        data_bytes = len(raw) - data_start
        entry_pixel_sum = 0
        nonzero_entries = 0
        for index in range(count):
            off = int.from_bytes(raw[offsets_start + index * 4:
                                     offsets_start + index * 4 + 4], "little")
            size = int.from_bytes(raw[sizes_start + index * 4:
                                      sizes_start + index * 4 + 4], "little")
            h = raw[headers_start + index * 16:headers_start + (index + 1) * 16]
            width = int.from_bytes(h[0:2], "little")
            height = int.from_bytes(h[2:4], "little")
            if width == 0 or height == 0:
                raise AuditError(f"GM1 record {index} has zero dimensions: {path}")
            if off > data_bytes or size > data_bytes - off:
                raise AuditError(f"GM1 record {index} payload is out of bounds: {path}")
            if data_type == 3 and size < 512:
                raise AuditError(f"TYPE_TILE record {index} lacks its 512-byte tile prefix: {path}")
            entry_pixel_sum += width * height
            nonzero_entries += int(size > 0)
        result.update({
            "kind": "gm1",
            "data_type": data_type,
            "entry_count": count,
            "table_bytes": data_start,
            "data_bytes": data_bytes,
            "entries_nonzero": nonzero_entries,
            "entry_pixels_sum": entry_pixel_sum,
        })
    elif path.lower().endswith(".tgx"):
        if len(raw) < 8:
            raise AuditError(f"TGX header too short: {path}")
        width = int.from_bytes(raw[0:4], "little")
        height = int.from_bytes(raw[4:8], "little")
        if not 1 <= width <= 8192 or not 1 <= height <= 8192:
            raise AuditError(f"TGX dimensions outside supported range: {path}")
        result.update({
            "kind": "tgx",
            "width": width,
            "height": height,
            "payload_bytes": len(raw) - 8,
        })
    else:
        raise AuditError(f"unexpected source type: {path}")
    return result



def audit_misc1_spans(path: str, raw: bytes) -> dict[str, object]:
    """Compare TYPE_MISC1 entry sizes with pixel bytes and the next-offset span.

    This is a bounds/provenance diagnostic, not permission to read beyond
    entry_size in the runtime decoder.
    """
    if len(raw) < 88 + 5120:
        raise AuditError(f"TYPE_MISC1 source too short: {path}")
    count = int.from_bytes(raw[12:16], "little")
    data_type = int.from_bytes(raw[20:24], "little")
    if data_type != 5 or not 1 <= count <= 2048:
        raise AuditError(f"expected TYPE_MISC1 GM1: {path}")
    offsets_start = 88 + 5120
    sizes_start = offsets_start + count * 4
    headers_start = sizes_start + count * 4
    data_start = headers_start + count * 16
    if data_start > len(raw):
        raise AuditError(f"TYPE_MISC1 table out of bounds: {path}")
    data_bytes = len(raw) - data_start

    records: list[dict[str, int]] = []
    starts: list[int] = []
    for index in range(count):
        off = int.from_bytes(
            raw[offsets_start + index * 4:offsets_start + index * 4 + 4], "little")
        size = int.from_bytes(
            raw[sizes_start + index * 4:sizes_start + index * 4 + 4], "little")
        h = raw[headers_start + index * 16:headers_start + (index + 1) * 16]
        width = int.from_bytes(h[0:2], "little")
        height = int.from_bytes(h[2:4], "little")
        if width == 0 or height == 0:
            raise AuditError(f"TYPE_MISC1 zero geometry: {path} record {index}")
        if off > data_bytes or size > data_bytes - off:
            raise AuditError(f"TYPE_MISC1 declared entry range OOB: {path} record {index}")
        required = width * height * 2
        records.append({
            "index": index,
            "offset": off,
            "entry_size": size,
            "width": width,
            "height": height,
            "offset_y": int.from_bytes(h[6:8], "little"),
            "tile_offset_y": int.from_bytes(h[10:12], "little"),
            "part": h[8],
            "parts": h[9],
            "direction": h[12],
            "horizontal_offset": h[13],
            "part_width": h[14],
            "color": h[15],
            "required_rgb555_bytes": required,
        })
        starts.append(off)

    unique_starts = sorted(set(starts))
    next_start: dict[int, int] = {}
    for position, start in enumerate(unique_starts):
        next_start[start] = (
            unique_starts[position + 1]
            if position + 1 < len(unique_starts) else data_bytes
        )

    size_sufficient = 0
    span_sufficient = 0
    size_short_span_sufficient = 0
    span_insufficient = 0
    duplicate_start_records = 0
    samples: list[dict[str, int]] = []
    for item in records:
        off = item["offset"]
        required = item["required_rgb555_bytes"]
        size = item["entry_size"]
        span = next_start[off] - off
        safe_by_file = required <= data_bytes - off
        safe_by_next = safe_by_file and span >= required
        row_bytes = item["width"] * 2
        stored_rows, row_remainder = divmod(size, row_bytes)
        visible_rows = item["height"] - item["tile_offset_y"]
        if size >= required:
            size_sufficient += 1
        if safe_by_next:
            span_sufficient += 1
            if size < required:
                size_short_span_sufficient += 1
        else:
            span_insufficient += 1
        if starts.count(off) > 1:
            duplicate_start_records += 1
        if len(samples) < 5 and (size < required or not safe_by_next):
            samples.append({
                **item,
                "next_offset_span": span,
                "next_offset_rgb555_safe": int(safe_by_next),
                "stored_rows": stored_rows,
                "row_remainder": row_remainder,
                "height_minus_tile_offset_y": visible_rows,
            })

    return {
        "path": path,
        "bytes": len(raw),
        "entries": count,
        "data_bytes": data_bytes,
        "entry_size_at_least_rgb555_required": size_sufficient,
        "next_offset_span_at_least_rgb555_required": span_sufficient,
        "entry_size_short_but_next_span_sufficient": size_short_span_sufficient,
        "next_offset_span_insufficient_or_out_of_bounds": span_insufficient,
        "duplicate_offset_records": duplicate_start_records,
        "entry_size_is_whole_rows": sum(
            1 for item in records if item["entry_size"] % (item["width"] * 2) == 0
        ),
        "entry_size_rows_match_height_minus_tile_offset_y": sum(
            1 for item in records
            if item["entry_size"] // (item["width"] * 2) ==
               item["height"] - item["tile_offset_y"]
        ),
        "entry_size_rows_match_height_minus_offset_y": sum(
            1 for item in records
            if item["entry_size"] // (item["width"] * 2) ==
               item["height"] - item["offset_y"]
        ),
        "first_records_needing_review": samples,
        "note": "next-offset span is diagnostic only; runtime reads remain bounded by the declared entry size until semantics are proven.",
    }

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--probe", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    root = args.source_root.resolve(strict=True)
    commit = git(root, "rev-parse", "HEAD").strip()
    if commit != PINNED_COMMIT:
        raise AuditError(f"source revision mismatch: expected {PINNED_COMMIT}, got {commit}")

    license_path = root / "LICENSE"
    readme_path = root / "README.md"
    if not license_path.is_file() or not readme_path.is_file():
        raise AuditError("source README/License must be present")
    license_text = license_path.read_text(encoding="utf-8")
    readme_text = readme_path.read_text(encoding="utf-8")
    if not license_text.startswith("MIT License") or "hand-made by" not in readme_text:
        raise AuditError("expected MIT license and author texture attribution are absent")

    entries = tree_entries(root)
    comparison = compare_sets(entries)
    gm1_changes = len(comparison["gm1"]["changed"])
    tgx_changes = len(comparison["tgx"]["changed"])
    tgx_new = len(comparison["tgx"]["winter_only"])
    if (comparison["gm1"]["backup_files"], comparison["gm1"]["winter_files"],
        gm1_changes, comparison["gm1"]["identical"], comparison["gm1"]["common_paths"]) != (
        180, 180, 55, 125, 180
    ):
        raise AuditError("WinterMod GM1 tree comparison differs from the locked v1.1 inventory")
    if (comparison["tgx"]["winter_files"], tgx_changes, tgx_new) != (11, 9, 2):
        raise AuditError("WinterMod TGX tree comparison differs from the locked v1.1 inventory")

    source = []
    for path, meta in sorted(entries.items()):
        if path.startswith("Winter mod files/") and path.lower().endswith((".gm1", ".tgx")):
            source.append(inspect_source_file(root, path, str(meta["blob_sha1"])))

    gm1_files = [x for x in source if x["kind"] == "gm1"]
    tgx_files = [x for x in source if x["kind"] == "tgx"]
    if len(gm1_files) != 180 or len(tgx_files) != 11:
        raise AuditError("unexpected local source payload count")

    probe_paths = [str(root / str(x["path"])) for x in source]
    completed = subprocess.run(
        [str(args.probe.resolve(strict=True)), *probe_paths],
        check=False, capture_output=True, text=True
    )
    if completed.returncode != 0:
        raise AuditError(
            "native C probe could not validate all asset metadata: "
            + completed.stderr[-4000:]
        )
    probe_results = [json.loads(line) for line in completed.stdout.splitlines() if line.strip()]
    if len(probe_results) != len(source) or any(x.get("metadata_ok") is not True for x in probe_results):
        raise AuditError("native C probe did not validate every selected source asset")

    misc1_names = (
        "tile_chevrons.gm1",
        "tile_cliffs.gm1",
        "tile_rocks_chevrons.gm1",
        "tile_walls.gm1",
    )
    misc1_comparison: list[dict[str, object]] = []
    for name in misc1_names:
        winter_path = f"Winter mod files/gm/{name}"
        backup_path = f"Backup files/gm/{name}"
        winter_meta = entries.get(winter_path)
        backup_meta = entries.get(backup_path)
        if winter_meta is None or backup_meta is None:
            raise AuditError(f"missing TYPE_MISC1 winter/base pair: {name}")
        winter_report = audit_misc1_spans(
            winter_path, (root / winter_path).read_bytes())
        backup_report = audit_misc1_spans(
            backup_path, (root / backup_path).read_bytes())
        misc1_comparison.append({
            "name": name,
            "backup_git_blob_sha1": backup_meta["blob_sha1"],
            "winter_git_blob_sha1": winter_meta["blob_sha1"],
            "backup": backup_report,
            "winter": winter_report,
        })

    backup_probe_paths = [
        str(root / f"Backup files/gm/{name}") for name in misc1_names
    ]
    backup_probe = subprocess.run(
        [str(args.probe.resolve(strict=True)), *backup_probe_paths],
        check=False, capture_output=True, text=True
    )
    if backup_probe.returncode != 0:
        raise AuditError(
            "native C probe could not inspect author backup TYPE_MISC1 files: "
            + backup_probe.stderr[-4000:]
        )
    backup_probe_results = [
        json.loads(line) for line in backup_probe.stdout.splitlines() if line.strip()
    ]
    if len(backup_probe_results) != len(misc1_names) or any(
        x.get("metadata_ok") is not True for x in backup_probe_results
    ):
        raise AuditError("native C probe did not validate all author backup TYPE_MISC1 files")

    for pair, base_probe in zip(misc1_comparison, backup_probe_results):
        pair["backup_native_probe"] = base_probe

    by_type = Counter(str(x["data_type"]) for x in gm1_files)
    decode_failures = sum(int(x.get("decode_failures", 0)) for x in probe_results)
    decode_passes = sum(int(x.get("decoded_entries", 0)) for x in probe_results)
    tile_files = [x for x in probe_results if x.get("kind") == "gm1" and x.get("data_type") == 3]
    tile_collection_ok = sum(int(x.get("tile_decode_ok", 0)) for x in tile_files)
    tile_collection_failed = len(tile_files) - tile_collection_ok
    type5_skipped = sum(int(x.get("type5_entries_skipped", 0)) for x in probe_results)
    tgx_results = [x for x in probe_results if x.get("kind") == "tgx"]
    tgx_decode_pass = sum(bool(x.get("decode_ok")) for x in tgx_results)

    report = {
        "schema_version": 1,
        "source": {
            "repository": REPOSITORY,
            "commit": PINNED_COMMIT,
            "license": "MIT",
            "author_credit": "RazanCo; README states all in-game textures were hand-made using Krita",
            "license_sha256": sha256_file(license_path),
            "readme_sha256": sha256_file(readme_path),
        },
        "inventory": {
            "gm1_files": len(gm1_files),
            "gm1_bytes": sum(int(x["bytes"]) for x in gm1_files),
            "gm1_data_type_counts": dict(sorted(by_type.items())),
            "gm1_entries": sum(int(x["entry_count"]) for x in gm1_files),
            "tgx_files": len(tgx_files),
            "tgx_bytes": sum(int(x["bytes"]) for x in tgx_files),
            "winter_mod_files": len(source),
        },
        "comparison_to_author_backup_tree": comparison,
        "type5_backup_vs_winter_span_audit": misc1_comparison,
        "type5_backup_native_probe": backup_probe_results,
        "native_decoder_audit": {
            "files_probed": len(probe_results),
            "gm1_entries_decoded": decode_passes,
            "gm1_decode_failures": decode_failures,
            "type5_entries_skipped": type5_skipped,
            "tile_type_files": len(tile_files),
            "tile_collection_decodes_passed": tile_collection_ok,
            "tile_collection_decodes_not_ready": tile_collection_failed,
            "tgx_files_decoded": tgx_decode_pass,
            "tgx_files_not_decoded": len(tgx_results) - tgx_decode_pass,
            "note": "TYPE_MISC1 entries are decoded through the pinned C RGB555 path; decoder success is structural evidence, not an independent pixel-oracle comparison."
        },
        "assets": source,
        "probe": probe_results,
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, ensure_ascii=False, indent=2, sort_keys=True) + "\n",
                            encoding="utf-8")
    print(
        "WINTERMOD_SOURCE_AUDIT_PASS "
        f"gm1={len(gm1_files)} changed_gm1={gm1_changes} "
        f"tgx={len(tgx_files)} changed_tgx={tgx_changes} new_tgx={tgx_new} "
        f"type3_files={len(tile_files)} tile_ready={tile_collection_ok} "
        f"decode_failures={decode_failures} tgx_decoded={tgx_decode_pass}/11 "
        f"report={args.output}"
    )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (AuditError, OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        print(f"WINTERMOD_SOURCE_AUDIT_FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
