#!/usr/bin/env python3
"""Host-only self-test for the TGX differential harness; never a game/bake asset."""
import hashlib
import json
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[2]
compiler = shutil.which("cc") or shutil.which("gcc")
if compiler is None:
    raise SystemExit("C compiler is required")

with tempfile.TemporaryDirectory(prefix="stronghold-tgx-diff-") as temp:
    work = Path(temp)
    source = work / "fixture.tgx"
    oracle = work / "oracle"
    oracle.mkdir()
    c_output = work / "c.rgba"

    # Two opaque RGB555 literals, then an end-of-row token.
    source_bytes = struct.pack("<II", 2, 1) + bytes((0x01, 0x00, 0x7C, 0xE0, 0x03, 0x80))
    source.write_bytes(source_bytes)
    source_sha = hashlib.sha256(source_bytes).hexdigest()
    oracle_raw = struct.pack("<HH", 0xFC00, 0x83E0)
    (oracle / "image.argb1555").write_bytes(oracle_raw)
    (oracle / "source.txt").write_text(
        "reference_repository=https://github.com/PodeCaradox/Gm1KonverterCrossPlatform\n"
        "reference_revision=8402c8ddd232739052ef1de059a031a7b59fdc90\n"
        "reference_license=MIT\n"
        f"source_sha256={source_sha}\n"
        f"source_bytes={len(source_bytes)}\n"
        "width=2\nheight=1\n"
        f"raw_argb1555_sha256={hashlib.sha256(oracle_raw).hexdigest()}\n",
        encoding="utf-8"
    )

    binary = work / "dump_c_tgx"
    subprocess.run([
        compiler, "-std=c17", "-Wall", "-Wextra", "-Werror",
        "-I", str(root / "xbox360"),
        str(root / "tools/gm1-reference/dump_c_tgx.c"),
        str(root / "xbox360/tgx_decode.c"), "-o", str(binary)
    ], check=True)
    subprocess.run([str(binary), str(source), str(c_output)], check=True)

    compare = root / "tools/gm1-reference/compare_tgx.py"
    good = subprocess.run(
        [sys.executable, str(compare), str(source), str(oracle), str(c_output)],
        text=True, capture_output=True
    )
    if good.returncode != 0:
        raise SystemExit("expected pixel-identical comparison to PASS:\n" + good.stdout + good.stderr)
    report = json.loads((oracle / "tgx-differential-report.json").read_text())
    if report["status"] != "PASS" or report["pixels_compared"] != 2 or report["pixel_mismatches"] != 0:
        raise SystemExit("PASS report contract mismatch")

    # Pinned MIT TgxCodec treats legacy token types as one literal color.
    # Flag 3 (0x60) is not one of the four named token types, but still
    # consumes exactly one color and writes one pixel.
    legacy_stream = bytes((0x60, 0x00, 0x7C))
    legacy_source = struct.pack("<II", 1, 1) + legacy_stream
    source.write_bytes(legacy_source)
    subprocess.run([str(binary), str(source), str(c_output)], check=True)
    if c_output.read_bytes() != bytes((248, 0, 0, 255)):
        raise SystemExit("legacy token type did not decode as one literal pixel")

    # The reference continues parsing after the final newline and clips any
    # subsequent pixels outside the canvas. This also covers trailing
    # scanline-alignment bytes that form a valid legacy token.
    trailing_stream = bytes((0x00, 0x00, 0x7C, 0x80, 0x60, 0xE0, 0x03))
    trailing_source = struct.pack("<II", 1, 1) + trailing_stream
    source.write_bytes(trailing_source)
    subprocess.run([str(binary), str(source), str(c_output)], check=True)
    if c_output.read_bytes() != bytes((248, 0, 0, 255)):
        raise SystemExit("post-newline trailing token was not safely clipped")

    # Restore the baseline fixture before testing mismatch diagnostics.
    source.write_bytes(source_bytes)
    subprocess.run([str(binary), str(source), str(c_output)], check=True)

    # Prove that a single changed channel is detected and leaves a diagnostic.
    damaged = bytearray(c_output.read_bytes())
    damaged[0] ^= 0x08
    c_output.write_bytes(damaged)
    bad = subprocess.run(
        [sys.executable, str(compare), str(source), str(oracle), str(c_output)],
        text=True, capture_output=True
    )
    if bad.returncode == 0:
        raise SystemExit("one-channel mutation was incorrectly accepted")
    report = json.loads((oracle / "tgx-differential-report.json").read_text())
    if report["status"] != "FAIL" or report["pixel_mismatches"] != 1:
        raise SystemExit("FAIL report contract mismatch")
    diff = oracle / "c-vs-oracle-diff.ppm"
    if not diff.is_file() or diff.read_bytes()[:2] != b"P6":
        raise SystemExit("missing PPM mismatch diagnostic")

print("TGX_DIFFERENTIAL_HARNESS_SELFTEST_PASS positive=2_pixels legacy_token=1 trailing_clip=1 negative=1_pixel")
