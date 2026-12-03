#!/usr/bin/env python3
from __future__ import annotations

import importlib.util
import struct
import tempfile
import zlib
from pathlib import Path

script = Path("tools/bake/map_u16_be.py")
spec = importlib.util.spec_from_file_location("map_u16_be", script)
assert spec is not None and spec.loader is not None
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

source = struct.pack("<4H", 0x0001, 0x1234, 0xABCD, 0xFFFF)
result = module.bake(source, expected_count=4)
magic, version, kind, count, crc = module.HEADER.unpack_from(result)
payload = result[module.HEADER.size:]
assert (magic, version, kind, count) == (b"SHBE", 1, 1, 4)
assert payload == struct.pack(">4H", 0x0001, 0x1234, 0xABCD, 0xFFFF)
assert crc == (zlib.crc32(payload) & 0xFFFFFFFF)
assert module.bake(source, expected_count=4) == result

for bad, expected in ((b"", None), (b"\x00", None), (source, 3)):
    try:
        module.bake(bad, expected)
    except ValueError:
        pass
    else:
        raise AssertionError("invalid LE-u16 input was accepted")

with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    source_path = root / "height.le16"
    output_path = root / "height.shbe"
    source_path.write_bytes(source)
    import subprocess
    import sys
    completed = subprocess.run(
        [sys.executable, str(script), str(source_path), str(output_path), "--expected-count", "4"],
        check=False, capture_output=True, text=True,
    )
    assert completed.returncode == 0, completed.stderr
    assert output_path.read_bytes() == result

print("PASS: deterministic LE-u16 -> BE SHBE block, CRC and bounds")
