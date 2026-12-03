#!/usr/bin/env python3
"""CLI: make_gm1_smoke.py INPUT_GM1 OUTPUT_GM1 (one TYPE_TILE record)."""
import struct
import sys
from pathlib import Path

if len(sys.argv) != 3:
    raise SystemExit("usage: make_gm1_smoke.py INPUT_GM1 OUTPUT_GM1")
src = Path(sys.argv[1]).read_bytes()
if len(src) < 88 + 5120 or struct.unpack_from("<I", src, 12)[0] < 1:
    raise SystemExit("invalid GM1 input")
count = struct.unpack_from("<I", src, 12)[0]
kind = struct.unpack_from("<I", src, 20)[0]
if kind != 3:
    raise SystemExit(f"expected TYPE_TILE=3, got {kind}")
offsets = 88 + 5120
sizes = offsets + count * 4
headers = sizes + count * 4
data = headers + count * 16
entry_offset = struct.unpack_from("<I", src, offsets)[0]
entry_size = struct.unpack_from("<I", src, sizes)[0]
if entry_size < 512:
    raise SystemExit("first GM1 payload is shorter than the 512-byte ground diamond")
if data + entry_offset + entry_size > len(src):
    raise SystemExit("first GM1 payload out of bounds")
header = bytearray(src[:88])
struct.pack_into("<I", header, 12, 1)
out = bytes(header) + src[88:offsets] + struct.pack("<I", 0) + struct.pack("<I", 512) + src[headers:headers+16] + src[data+entry_offset:data+entry_offset+512]
Path(sys.argv[2]).write_bytes(out)
print(f"GM1_SMOKE_FIXTURE_PASS records=1 payload_bytes=512 bytes={len(out)} source_record=0 overlay=omitted_for_cli_smoke")
