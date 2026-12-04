#!/usr/bin/env python3
"""Aggregate real MAP section-1001 picture references by executable GM1 slot.

Builds the project's production MAP parser and GM1 picture resolver. Requires
the original MAP and GM1 files locally; only names, counts and hashes are
written to the output manifest.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shlex
import struct
import subprocess
import tempfile
from collections import Counter
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--maps-dir", type=Path, required=True)
    parser.add_argument("--gm-dir", type=Path, required=True)
    parser.add_argument("--registry-json", type=Path, required=True)
    parser.add_argument("--map-audit-json", type=Path, required=True)
    parser.add_argument("--repo-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cc", default="cc")
    args = parser.parse_args()

    repo = args.repo_root.resolve()
    maps_dir = args.maps_dir.resolve()
    gm_dir = args.gm_dir.resolve()
    records = json.loads(args.registry_json.read_text(encoding="utf-8"))["records"]
    map_audit = json.loads(args.map_audit_json.read_text(encoding="utf-8"))
    if len(records) != 190:
        raise SystemExit(f"expected 190 executable registry slots, got {len(records)}")

    gm_files = {
        path.stem.casefold(): path
        for path in gm_dir.glob("*.gm1")
        if path.is_file()
    }
    types = []
    gm_metadata = []
    for record in records:
        name = str(record["name"])
        if int(record["entry_count"]) == 0 or record.get("sha256") is None:
            types.append(0)
            gm_metadata.append(None)
            continue
        path = gm_files.get(name.casefold())
        if path is None:
            raise SystemExit(f"registered GM1 file missing: {name}.gm1")
        raw = path.read_bytes()
        count = struct.unpack_from("<I", raw, 12)[0]
        data_type = struct.unpack_from("<I", raw, 20)[0]
        if count != int(record["entry_count"]):
            raise SystemExit(f"GM1 entry-count mismatch: {path.name}")
        types.append(data_type)
        gm_metadata.append({
            "path": path,
            "bytes": len(raw),
            "sha256": hashlib.sha256(raw).hexdigest(),
            "data_type": data_type,
            "entry_count": count,
        })

    c_source = repo / "tools/research/map_gfx_asset_usage.c"
    map_dir_c = repo / "xbox360/map_directory.c"
    registry_c = repo / "xbox360/gm1_registry.c"
    blast_c = repo / "xbox360/third_party/zlib_blast/blast.c"
    for required in (c_source, map_dir_c, registry_c, blast_c):
        if not required.is_file():
            raise SystemExit(f"required source missing: {required}")

    map_files = sorted(
        (path for path in maps_dir.glob("*.map") if path.is_file()),
        key=lambda path: path.name.casefold(),
    )
    if not map_files:
        raise SystemExit(f"no MAP files found in {maps_dir}")

    aggregate = [0] * len(records)
    map_uses = [0] * len(records)
    with tempfile.TemporaryDirectory(prefix="stronghold-map-usage-") as temp:
        temp_dir = Path(temp)
        header = temp_dir / "stronghold1_registry_fixture.h"
        with header.open("w", encoding="utf-8") as out:
            out.write("#ifndef STRONGHOLD1_REGISTRY_FIXTURE_H\n")
            out.write("#define STRONGHOLD1_REGISTRY_FIXTURE_H\n")
            out.write("static const char *registry_names[] = {\n")
            for record in records:
                out.write(json.dumps(record["name"]) + ",\n")
            out.write("};\nstatic const uint32_t registry_counts[] = {\n")
            for record in records:
                out.write(f'{int(record["entry_count"])}u,\n')
            out.write("};\n")
            out.write("#define REGISTRY_COUNT (sizeof(registry_counts) / sizeof(registry_counts[0]))\n")
            out.write("#endif\n")

        executable = temp_dir / "map_gfx_asset_usage"
        command = shlex.split(args.cc) + [
            "-std=c17", "-O2", "-Wall", "-Wextra", "-Werror",
            f"-I{repo / 'xbox360'}", f"-I{temp_dir}",
            str(c_source), str(map_dir_c), str(registry_c), str(blast_c),
            "-o", str(executable),
        ]
        subprocess.run(command, check=True)

        for map_path in map_files:
            run = subprocess.run(
                [str(executable), str(map_path)],
                check=False, capture_output=True, text=True,
            )
            if run.returncode != 0:
                raise SystemExit(
                    f"usage scan failed for {map_path.name}: "
                    f"exit={run.returncode}; stderr={run.stderr.strip()}"
                )
            fields = run.stdout.strip().split("\t")
            used = set()
            for field in fields[2:]:
                slot_text, hits_text = field.split("=", 1)
                slot = int(slot_text)
                hits = int(hits_text)
                if slot >= len(records) or slot in used or hits <= 0:
                    raise SystemExit(f"invalid slot-use record in {map_path.name}")
                used.add(slot)
                aggregate[slot] += hits
                map_uses[slot] += 1

    assets = []
    by_type: dict[int, dict[str, int]] = {}
    for slot, total_hits in enumerate(aggregate):
        if total_hits == 0:
            continue
        record = records[slot]
        metadata = gm_metadata[slot]
        if metadata is None:
            raise SystemExit(f"placeholder slot was referenced: {record['name']}")
        data_type = metadata["data_type"]
        bucket = by_type.setdefault(data_type, {"distinct_assets": 0, "picture_references": 0})
        bucket["distinct_assets"] += 1
        bucket["picture_references"] += total_hits
        assets.append({
            "registry_slot": slot,
            "name": metadata["path"].name,
            "data_type": data_type,
            "entry_count": metadata["entry_count"],
            "map_count_referencing_asset": map_uses[slot],
            "section_1001_picture_references": total_hits,
            "bytes": metadata["bytes"],
            "sha256": metadata["sha256"],
        })

    expected = (
        int(map_audit["total_gfx_values"]) -
        int(map_audit["total_ffff_sentinel_candidates"])
    )
    resolved = sum(aggregate)
    if resolved != expected:
        raise SystemExit(
            f"reference total mismatch: resolved={resolved}, expected={expected}"
        )

    summary = {
        "schema": "stronghold1-map-gfx-asset-usage-v1",
        "source_commit": map_audit["source_commit"],
        "executable_sha256": map_audit["executable_sha256"],
        "map_audit": "docs/data/STRONGHOLD1_MAP_GFX_AUDIT_REV79.json",
        "gm_registry": "docs/data/STRONGHOLD1_GM_REGISTRY_REV77.json",
        "map_count": len(map_files),
        "section_1001_nonzero_values_including_sentinels": int(map_audit["total_gfx_values"]),
        "zero_values": int(map_audit["total_zero_values"]),
        "unresolved_0xffff_sentinel_candidates": int(map_audit["total_ffff_sentinel_candidates"]),
        "ordinary_picture_references_resolved": resolved,
        "distinct_gm1_assets_referenced": len(assets),
        "interpretation": (
            "Section 1001 is a global executable-ordered GM1 picture-ID layer, "
            "not a terrain-only TYPE_TILE index. It references multiple GM1 "
            "data types; runtime rendering must dispatch by the resolved GM1 "
            "file/data type."
        ),
        "by_data_type": {str(k): v for k, v in sorted(by_type.items())},
        "assets": assets,
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "status": "PASS",
        "maps": len(map_files),
        "distinct_assets": len(assets),
        "resolved_picture_references": resolved,
        "by_data_type": summary["by_data_type"],
        "output": str(args.output),
    }, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
