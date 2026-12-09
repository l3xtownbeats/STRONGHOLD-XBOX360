#!/usr/bin/env python3
"""Audit original Stronghold MAP section-1001 IDs against the EXE GM1 registry.

Requires a host C compiler. It compiles the project's MAP parser/decompressor
and GM1 resolver, then processes every top-level *.map file in the supplied
directory. Commercial MAP/GM1 payloads are read locally and never copied.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shlex
import subprocess
import tempfile
from pathlib import Path


SOURCE_COMMIT = "71d3638a3cb9a9bb6657364efa9e4a65cb194aa9"
EXECUTABLE_SHA256 = "28e538e3d0a116ac3637d1bb20abbc80d4577a66f7ce6812e4408c9dd5718459"
REGISTRY_PATH = "docs/data/STRONGHOLD1_GM_REGISTRY_REV77.json"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--maps-dir", type=Path, required=True)
    parser.add_argument("--registry-json", type=Path, required=True)
    parser.add_argument("--repo-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cc", default="cc")
    args = parser.parse_args()

    repo = args.repo_root.resolve()
    maps_dir = args.maps_dir.resolve()
    records = json.loads(args.registry_json.read_text(encoding="utf-8"))["records"]
    if len(records) != 190:
        raise SystemExit(f"expected 190 Stronghold 1 registry slots, got {len(records)}")

    c_source = repo / "tools/research/map_gfx_registry_audit.c"
    map_dir_c = repo / "xbox360/map_directory.c"
    registry_c = repo / "xbox360/gm1_registry.c"
    blast_c = repo / "xbox360/third_party/zlib_blast/blast.c"
    for required in (c_source, map_dir_c, registry_c, blast_c):
        if not required.is_file():
            raise SystemExit(f"required source file missing: {required}")

    with tempfile.TemporaryDirectory(prefix="stronghold-map-gfx-") as temp:
        temp_dir = Path(temp)
        header = temp_dir / "stronghold1_registry_fixture.h"
        with header.open("w", encoding="utf-8") as out:
            out.write("#ifndef STRONGHOLD1_REGISTRY_FIXTURE_H\n")
            out.write("#define STRONGHOLD1_REGISTRY_FIXTURE_H\n")
            out.write("static const char *registry_names[] = {\n")
            for item in records:
                out.write(json.dumps(item["name"]) + ",\n")
            out.write("};\nstatic const uint32_t registry_counts[] = {\n")
            for item in records:
                out.write(f'{int(item["entry_count"])}u,\n')
            out.write("};\n")
            out.write("#define REGISTRY_COUNT (sizeof(registry_counts) / sizeof(registry_counts[0]))\n")
            out.write("#endif\n")

        executable = temp_dir / "map_gfx_registry_audit"
        command = shlex.split(args.cc) + [
            "-std=c17", "-O2", "-Wall", "-Wextra", "-Werror",
            f"-I{repo / 'xbox360'}", f"-I{temp_dir}",
            str(c_source), str(map_dir_c), str(registry_c), str(blast_c),
            "-o", str(executable),
        ]
        subprocess.run(command, check=True)

        map_files = sorted(
            (path for path in maps_dir.glob("*.map") if path.is_file()),
            key=lambda path: path.name.casefold(),
        )
        if not map_files:
            raise SystemExit(f"no top-level .map files found in {maps_dir}")

        results = []
        for map_path in map_files:
            run = subprocess.run(
                [str(executable), str(map_path)],
                check=False, capture_output=True, text=True,
            )
            if run.returncode != 0:
                raise SystemExit(
                    f"MAP audit failed for {map_path.name}: "
                    f"exit={run.returncode}; stderr={run.stderr.strip()}"
                )
            fields = run.stdout.strip().split("\t")
            item = {"name": map_path.name}
            for field in fields[1:]:
                key, value = field.split("=", 1)
                item[key] = int(value)
            raw = map_path.read_bytes()
            item["sha256"] = hashlib.sha256(raw).hexdigest()
            item["gfx_crc_valid"] = item.pop("crc") == 1
            if item["bytes"] != len(raw) or item["values"] + item["zeros"] != 80400:
                raise SystemExit(f"unexpected section-1001 dimensions: {map_path.name}")
            if not item["gfx_crc_valid"] or item["invalid"] != 0:
                raise SystemExit(f"invalid GFX references or CRC: {map_path.name}")
            results.append(item)

    total = lambda key: sum(int(item[key]) for item in results)
    exceptions = []
    for item in results:
        if item["ffff_sentinel"]:
            exceptions.append({
                "map": item["name"],
                "value": 65535,
                "occurrences": item["ffff_sentinel"],
                "status": "UNRESOLVED_SENTINEL_CANDIDATE",
                "also_marked_0xffff_in_section_1033": (
                    item["ffff_section1033_matches"] == item["ffff_sentinel"]
                ),
                "serialized_tile_index": 241 if item["name"] in {
                    "mission9.map", "mission20.map"
                } else None,
            })

    summary = {
        "schema": "stronghold1-map-gfx-registry-audit-v1",
        "source_commit": SOURCE_COMMIT,
        "executable_sha256": EXECUTABLE_SHA256,
        "gm_registry_manifest": REGISTRY_PATH,
        "gm_registry_total_picture_entries": sum(
            int(item["entry_count"]) for item in records
        ),
        "map_count": len(results),
        "total_map_bytes": total("bytes"),
        "all_map_containers_parsed": True,
        "all_gfx_sections_decoded": True,
        "all_gfx_section_crc_valid": all(x["gfx_crc_valid"] for x in results),
        "gfx_section_uncompressed_bytes": 160800,
        "gfx_values_per_map": 80400,
        "total_gfx_values": total("values"),
        "total_zero_values": total("zeros"),
        "total_ffff_sentinel_candidates": total("ffff_sentinel"),
        "ffff_candidates_also_marked_in_section_1033": total(
            "ffff_section1033_matches"
        ),
        "total_unresolved_non_ffff_values": total("invalid"),
        "max_valid_picture_id": max(x["max_valid"] for x in results),
        "unique_picture_ids_sum_per_map": total("unique_ids"),
        "registry_slot_uses_across_maps": total("resolved_slots"),
        "exception_review": exceptions,
        "files": results,
        "handling": (
            "0xFFFF candidates are excluded from the picture resolver and are "
            "not clamped, masked, or declared valid. Their engine semantics "
            "remain unverified."
        ),
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "status": "PASS_WITH_SENTINEL_CANDIDATES",
        "map_count": summary["map_count"],
        "total_gfx_values": summary["total_gfx_values"],
        "zero_values": summary["total_zero_values"],
        "ffff_candidates": summary["total_ffff_sentinel_candidates"],
        "section_1033_matching_markers": (
            summary["ffff_candidates_also_marked_in_section_1033"]
        ),
        "unresolved_non_ffff_values": summary["total_unresolved_non_ffff_values"],
        "max_valid_picture_id": summary["max_valid_picture_id"],
        "output": str(args.output),
    }, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
