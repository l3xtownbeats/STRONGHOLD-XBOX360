#!/usr/bin/env python3
"""Offline deterministic LE-u16 to Xenon-native BE asset block baker."""

from __future__ import annotations

import argparse
import struct
import sys
import zlib
from pathlib import Path

HEADER = struct.Struct(">4sHHII")
MAGIC = b"SHBE"
VERSION = 1
KIND_U16 = 1


def bake(source: bytes, expected_count: int | None = None) -> bytes:
    if len(source) == 0 or len(source) % 2:
        raise ValueError("input must contain a non-empty whole number of u16 values")
    count = len(source) // 2
    if expected_count is not None and count != expected_count:
        raise ValueError(f"expected {expected_count} u16 values, found {count}")

    values = struct.unpack(f"<{count}H", source)
    payload = struct.pack(f">{count}H", *values)
    checksum = zlib.crc32(payload) & 0xFFFFFFFF
    return HEADER.pack(MAGIC, VERSION, KIND_U16, count, checksum) + payload


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="little-endian u16 source")
    parser.add_argument("output", type=Path, help="big-endian SHBE output")
    parser.add_argument("--expected-count", type=int)
    args = parser.parse_args()

    try:
        result = bake(args.source.read_bytes(), args.expected_count)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        temporary = args.output.with_name(args.output.name + ".tmp")
        temporary.write_bytes(result)
        temporary.replace(args.output)
    except (OSError, ValueError, struct.error) as exc:
        print(f"BE_BAKE_FAIL: {exc}", file=sys.stderr)
        return 1

    print(
        f"BE_BAKE_PASS file={args.output.name} values={(len(result)-HEADER.size)//2} "
        f"bytes={len(result)} sha256-input-crc32=0x{HEADER.unpack_from(result)[4]:08X}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
