#!/usr/bin/env python3
"""Build a reproducible pcrecomp function catalog for the exact Stronghold HD EXE.

This step performs PE/IAT analysis and recursive-descent function recovery only.
It deliberately does not compile or execute generated C until the Xenon CPU ABI
bridge is complete.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import subprocess
import sys
from pathlib import Path

EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
EXPECTED_SIZE = 2_787_616
PCRECOMP_REVISION = "904ac3129d0c9d05efbeec19a1dce6abbe7f5d26"
ROOT = Path(__file__).resolve().parents[1]
DISASM = ROOT / "third_party/pcrecomp/tools/disasm/disasm32.py"


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("exe", type=Path, help="exact Stronghold HD Stronghold.exe")
    ap.add_argument("--out-dir", type=Path,
                    default=Path("build/stronghold-hd-recomp"))
    ap.add_argument("--min-size", type=int, default=1)
    ap.add_argument("--full", action="store_true",
                    help="include recovered basic blocks and instruction bytes in JSON")
    ap.add_argument("--seed-functions", type=Path,
                    help="optional JSON list of additional verified function VAs")
    ap.add_argument("--seed-aliases", type=Path,
                    help="optional JSON list of verified indirect-dispatch labels inside existing functions")
    args = ap.parse_args()

    exe = args.exe.resolve()
    if not exe.is_file():
        ap.error(f"executable not found: {exe}")
    actual_size = exe.stat().st_size
    actual_hash = sha256(exe)
    if actual_size != EXPECTED_SIZE or actual_hash != EXPECTED_SHA256:
        raise SystemExit(
            "Refusing an unpinned input: "
            f"{actual_size} bytes, SHA-256 {actual_hash}; "
            f"expected {EXPECTED_SIZE} bytes, SHA-256 {EXPECTED_SHA256}"
        )
    if not DISASM.is_file():
        raise SystemExit(f"pcrecomp disassembler missing: {DISASM}")

    out_dir = args.out_dir.resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    catalog = out_dir / "functions.json"
    bounds = out_dir / "funcs.txt"
    manifest = out_dir / "manifest.json"

    cmd = [
        sys.executable, str(DISASM), str(exe),
        "--output", str(catalog),
        "--min-size", str(args.min_size),
    ]
    if args.seed_functions:
        cmd.extend(["--seed-functions", str(args.seed_functions.resolve())])
    if args.seed_aliases:
        cmd.extend(["--seed-aliases", str(args.seed_aliases.resolve())])
    if args.full:
        cmd.append("--full")
    print("Running pinned pcrecomp recursive-descent disassembler:")
    print(" ".join(cmd), flush=True)
    subprocess.run(cmd, check=True)

    data = json.loads(catalog.read_text(encoding="utf-8"))
    functions = data.get("functions", [])
    if not functions:
        raise SystemExit("pcrecomp returned an empty function catalog")

    lines = []
    for item in sorted(functions, key=lambda x: int(x["address"])):
        address = int(item["address"])
        size = int(item["size"])
        name = str(item.get("name") or f"sub_{address:08X}")
        if address < 0 or size <= 0:
            raise SystemExit(f"invalid recovered function record: {item}")
        lines.append(f"0x{address:08X} {size} {name}")
    bounds.write_text("\n".join(lines) + "\n", encoding="utf-8")

    stats = data.get("stats", {})
    output = {
        "input": {
            "filename": exe.name,
            "size_bytes": actual_size,
            "sha256": actual_hash,
        },
        "pcrecomp": {
            "repository": "sp00nznet/pcrecomp",
            "revision": PCRECOMP_REVISION,
            "disassembler": "tools/disasm/disasm32.py",
        },
        "recovery": stats,
        "full_cfg": args.full,
        "artifacts": {
            "catalog": str(catalog),
            "bounds": str(bounds),
        },
        "status": "function-catalog-only; no lifted C was compiled or executed",
    }
    manifest.write_text(json.dumps(output, indent=2) + "\n", encoding="utf-8")
    print(f"Recovered functions: {len(functions):,}")
    print(f"Catalog: {catalog}")
    print(f"Lifter bounds: {bounds}")
    print(f"Manifest: {manifest}")
    print("NOTE: catalog is a recovery result, not proof of complete CFG coverage.")
    print("NOTE: generated C remains gated on the Xenon CPU/memory ABI bridge.")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except subprocess.CalledProcessError as exc:
        raise SystemExit(f"pcrecomp disassembly failed with exit code {exc.returncode}")
