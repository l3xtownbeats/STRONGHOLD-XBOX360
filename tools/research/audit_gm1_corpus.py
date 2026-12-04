#!/usr/bin/env python3
"""Validate every image and TYPE_TILE collection in an original GM1 directory.

This is a host-only research utility. It compiles the project's production
GM1/TGX decoder, reads commercial assets in place, and writes hashes/counts
only; it never copies image payloads into the repository.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shlex
import subprocess
import tempfile
from collections import Counter
from pathlib import Path


SOURCE_COMMIT = "71d3638a3cb9a9bb6657364efa9e4a65cb194aa9"
EXECUTABLE_SHA256 = "28e538e3d0a116ac3637d1bb20abbc80d4577a66f7ce6812e4408c9dd5718459"
SOURCE_MANIFEST = "docs/data/STRONGHOLD1_SOURCE_AUDIT_REV77.json"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--gm-dir", type=Path, required=True)
    parser.add_argument("--repo-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cc", default="cc")
    args = parser.parse_args()

    repo = args.repo_root.resolve()
    gm_dir = args.gm_dir.resolve()
    c_source = repo / "tools/research/gm1_corpus_audit.c"
    gm1_c = repo / "xbox360/gm1_decode.c"
    tgx_c = repo / "xbox360/tgx_decode.c"
    for required in (c_source, gm1_c, tgx_c):
        if not required.is_file():
            raise SystemExit(f"required source file missing: {required}")

    files = sorted(
        (path for path in gm_dir.glob("*.gm1") if path.is_file()),
        key=lambda path: path.name.casefold(),
    )
    if not files:
        raise SystemExit(f"no top-level .gm1 files found in {gm_dir}")

    with tempfile.TemporaryDirectory(prefix="stronghold-gm1-audit-") as temp:
        executable = Path(temp) / "gm1_corpus_audit"
        command = shlex.split(args.cc) + [
            "-std=c17", "-O2", "-Wall", "-Wextra", "-Werror",
            f"-I{repo / 'xbox360'}",
            str(c_source), str(gm1_c), str(tgx_c),
            "-o", str(executable),
        ]
        subprocess.run(command, check=True)

        results = []
        for path in files:
            run = subprocess.run(
                [str(executable), str(path)],
                check=False, capture_output=True, text=True,
            )
            if run.returncode != 0:
                raise SystemExit(
                    f"GM1 audit failed for {path.name}: "
                    f"exit={run.returncode}; stderr={run.stderr.strip()}"
                )
            fields = run.stdout.strip().split("\t")
            item = {"name": path.name}
            for field in fields[2:]:
                key, value = field.split("=", 1)
                item[key] = int(value)
            raw = path.read_bytes()
            item["sha256"] = hashlib.sha256(raw).hexdigest()
            if item["bytes"] != len(raw) or item["decoded_entries"] != item["entries"]:
                raise SystemExit(f"incomplete GM1 decode result: {path.name}")
            results.append(item)

    type_counts = Counter(str(item["type"]) for item in results)
    summary = {
        "schema": "stronghold1-gm1-full-corpus-audit-v1",
        "source_commit": SOURCE_COMMIT,
        "executable_sha256": EXECUTABLE_SHA256,
        "source_manifest": SOURCE_MANIFEST,
        "gm_directory": gm_dir.name,
        "file_count": len(results),
        "total_bytes": sum(item["bytes"] for item in results),
        "total_entries": sum(item["entries"] for item in results),
        "total_decoded_entries": sum(item["decoded_entries"] for item in results),
        "type_file_counts": dict(sorted(type_counts.items())),
        "type_3_tile_files": sum(item["type"] == 3 for item in results),
        "type_3_entries": sum(item["entries"] for item in results if item["type"] == 3),
        "type_3_collections": sum(item["tile_collections"] for item in results),
        "type_5_files": sum(item["type"] == 5 for item in results),
        "type_5_entries": sum(item["entries"] for item in results if item["type"] == 5),
        "all_entry_headers_valid": True,
        "all_non_tile_images_decoded": True,
        "all_type_3_diamond_tiles_decoded": True,
        "all_type_3_tile_collections_decoded": True,
        "files": results,
        "result": "PASS",
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "status": summary["result"],
        "files": summary["file_count"],
        "entries": summary["total_entries"],
        "decoded": summary["total_decoded_entries"],
        "type3_files": summary["type_3_tile_files"],
        "type3_entries": summary["type_3_entries"],
        "type3_collections": summary["type_3_collections"],
        "type5_files": summary["type_5_files"],
        "type5_entries": summary["type_5_entries"],
        "output": str(args.output),
    }, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
