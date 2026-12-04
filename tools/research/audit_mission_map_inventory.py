#!/usr/bin/env python3
"""Audit numeric Stronghold mission MAP files without assigning campaign semantics."""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
from pathlib import Path
from typing import Any

RESEARCH_DIR = Path(__file__).resolve().parent
if str(RESEARCH_DIR) not in sys.path:
    sys.path.insert(0, str(RESEARCH_DIR))
from audit_map_corpus_structure import parse_map_bytes  # noqa: E402

MISSION_NAME = re.compile(r"mission([0-9]+)[.]map$", re.IGNORECASE)
SUPPORTED_SIZES = {160, 200, 300, 400}


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def scan_source(root: Path) -> dict[int, dict[str, Any]]:
    if not root.is_dir():
        raise ValueError(f"MAP root is not a directory: {root}")
    found: dict[int, dict[str, Any]] = {}
    for path in sorted(root.rglob("*"), key=lambda item: item.as_posix().casefold()):
        if not path.is_file():
            continue
        match = MISSION_NAME.fullmatch(path.name)
        if match is None:
            continue
        mission_id = int(match.group(1))
        if mission_id in found:
            raise ValueError(f"duplicate numeric mission id {mission_id}: {path}")

        raw = path.read_bytes()
        parsed = parse_map_bytes(raw, path.name)
        section = next((entry for entry in parsed["sections"] if entry["id"] == 1050), None)
        if section is None:
            raise ValueError(f"{path}: MAP section 1050 is missing")
        if (section["compression"] != 0 or section["uncompressed_size"] != 4
                or section["stored_size"] != 4):
            raise ValueError(f"{path}: section 1050 is not a four-byte raw value")
        payload_offset = parsed["directory_offset"] + parsed["directory_size"] + section["offset"]
        if payload_offset < 0 or payload_offset + 4 > len(raw):
            raise ValueError(f"{path}: section 1050 payload is out of bounds")
        map_size = int.from_bytes(raw[payload_offset:payload_offset + 4], "little")
        if map_size not in SUPPORTED_SIZES:
            raise ValueError(f"{path}: unsupported section-1050 map size {map_size}")

        found[mission_id] = {
            "file": path.name,
            "relative_path": path.relative_to(root).as_posix(),
            "bytes": len(raw),
            "sha256": hashlib.sha256(raw).hexdigest(),
            "map_size": map_size,
            "section_count": parsed["section_count"],
        }
    if not found:
        raise ValueError(f"no numeric mission*.map files found under {root}")
    return found


def build_inventory(original_root: Path, hd_root: Path) -> dict[str, Any]:
    original = scan_source(original_root)
    hd = scan_source(hd_root)
    ids = sorted(set(original) | set(hd))
    maps = []
    for mission_id in ids:
        old = original.get(mission_id)
        new = hd.get(mission_id)
        identical = bool(old is not None and new is not None
                         and old["bytes"] == new["bytes"]
                         and old["sha256"] == new["sha256"])
        maps.append({"mission_id": mission_id, "original": old, "hd": new,
                     "byte_identical": identical})
    return {
        "schema_version": 1,
        "scope": "Numeric mission*.map inventory only; no campaign or game-mode inference.",
        "original_mission_map_count": len(original),
        "hd_mission_map_count": len(hd),
        "union_mission_ids": ids,
        "matched_names": len(set(original) & set(hd)),
        "byte_identical_matches": sum(bool(row["byte_identical"]) for row in maps),
        "missing_from_original": sorted(set(hd) - set(original)),
        "missing_from_hd": sorted(set(original) - set(hd)),
        "maps": maps,
    }


def render_markdown(report: dict[str, Any]) -> str:
    lines = [
        "# Numeric mission MAP inventory", "",
        "Mission filenames are not campaign or game-mode mappings.", "",
        "| File | Map side | Bytes | SHA-256 |", "|---|---:|---:|---|",
    ]
    for row in report["maps"]:
        source = row["original"] or row["hd"]
        lines.append(f"| {source['file']} | {source['map_size']} | {source['bytes']:,} | {source['sha256']} |")
    lines += [
        "",
        f"Original: {report['original_mission_map_count']}; HD: {report['hd_mission_map_count']}; "
        f"matching numeric IDs: {report['matched_names']}; byte-identical: {report['byte_identical_matches']}.",
        "",
        "The audit validates MAP framing and raw section 1050 only. It does not decompress all sections, "
        "verify all section CRCs, or infer campaigns, objectives, stockpiles, unlocks or mission rules.",
        "",
    ]
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original_root", type=Path)
    parser.add_argument("hd_root", type=Path)
    parser.add_argument("--json-out", type=Path, required=True)
    parser.add_argument("--markdown-out", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        report = build_inventory(args.original_root, args.hd_root)
    except (OSError, ValueError, KeyError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2
    args.json_out.parent.mkdir(parents=True, exist_ok=True)
    args.markdown_out.parent.mkdir(parents=True, exist_ok=True)
    args.json_out.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    args.markdown_out.write_text(render_markdown(report), encoding="utf-8")
    print(json.dumps({
        "original": report["original_mission_map_count"],
        "hd": report["hd_mission_map_count"],
        "matched": report["matched_names"],
        "byte_identical": report["byte_identical_matches"],
    }))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
