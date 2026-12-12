#!/usr/bin/env python3
"""Verify the owner-staged original Stronghold HD GameData tree."""
from __future__ import annotations
import argparse
import importlib.util
from pathlib import Path

SCRIPT = Path(__file__).with_name("stage_hd_gamedata.py")
SPEC = importlib.util.spec_from_file_location("stage_hd_gamedata", SCRIPT)
if SPEC is None or SPEC.loader is None:
    raise SystemExit("cannot load stage_hd_gamedata.py")
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data_root", type=Path)
    args = parser.parse_args()
    try:
        result = MODULE.verify_gamedata_manifest(args.data_root)
    except (OSError, KeyError, TypeError, ValueError) as error:
        parser.exit(1, f"HD_GAMEDATA_VERIFY_FAIL: {error}\n")
    print(
        "HD_GAMEDATA_VERIFY_PASS "
        f"files={result['files']} bytes={result['bytes']} maps={result['maps']} "
        f"gm1={result['gm1']} tgx={result['tgx']} "
        f"pc_binaries_excluded={result['pc_binaries_excluded']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
