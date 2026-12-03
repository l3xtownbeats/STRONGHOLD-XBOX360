#!/usr/bin/env python3
"""Create deterministic, non-copyrighted host fixtures for smoke tests."""
from __future__ import annotations
import argparse
import struct
from pathlib import Path

def build_gm1() -> bytes:
    header_bytes, palette_bytes, count = 88, 5120, 1
    offsets_at = header_bytes + palette_bytes
    sizes_at = offsets_at + count * 4
    headers_at = sizes_at + count * 4
    data_at = headers_at + count * 16
    payload = bytes(512)
    data = bytearray(data_at + len(payload))
    struct.pack_into("<I", data, 12, count)
    struct.pack_into("<I", data, 20, 3)
    struct.pack_into("<I", data, offsets_at, 0)
    struct.pack_into("<I", data, sizes_at, len(payload))
    struct.pack_into("<HHHHBBHBBBB", data, headers_at,
                     30, 16, 0, 0, 0, 1, 0, 0, 0, 30, 0)
    data[data_at:] = payload
    return bytes(data)

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output_directory", type=Path)
    args = parser.parse_args()
    args.output_directory.mkdir(parents=True, exist_ok=True)
    (args.output_directory / "tile_land8.gm1").write_bytes(build_gm1())
    (args.output_directory / "spot-check.map").write_bytes(b"STRONGHOLD-HOST-MAP-FIXTURE-V1\n")
    print("HOST_FORMAT_FIXTURES_PASS gm1_records=1 map=opaque_fixture copyrighted_assets=0")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
