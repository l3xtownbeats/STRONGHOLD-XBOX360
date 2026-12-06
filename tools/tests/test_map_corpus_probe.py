#!/usr/bin/env python3
"""Exercise the MAP corpus probe with a deterministic, non-copyrighted container."""
from __future__ import annotations

import hashlib
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

TILE_COUNT = 80400
SECTION_IDS = (1001, 1002, 1003, 1036, 1037)


def le32(value: int) -> bytes:
    return struct.pack("<I", value)


def section_payload(section_id: int) -> bytes:
    if section_id == 1001:
        values = (0, 1, 1, 65535)
        return struct.pack("<" + "H" * TILE_COUNT,
                           *(values[i % len(values)] for i in range(TILE_COUNT)))
    if section_id == 1002:
        return struct.pack("<" + "H" * TILE_COUNT,
                           *(i % 6422 for i in range(TILE_COUNT)))
    if section_id == 1003:
        values = (0, 512, 0x80000000, 0xFFFFFFFF)
        return struct.pack("<" + "I" * TILE_COUNT,
                           *(values[i % len(values)] for i in range(TILE_COUNT)))
    if section_id == 1036:
        return struct.pack("<" + "H" * TILE_COUNT,
                           *((i * 7) % 65536 for i in range(TILE_COUNT)))
    if section_id == 1037:
        return bytes(i % 8 for i in range(TILE_COUNT))
    raise AssertionError(f"unexpected section ID {section_id}")


def build_fixture() -> bytes:
    # Preview: 12-byte header + one opaque byte. The container parser validates
    # the declared lengths; this host fixture intentionally does not decode it.
    preview_payload = b"\x00"
    preview_size = 12 + len(preview_payload)
    data = bytearray(le32(0xFFFFFFFF) + le32(preview_size) +
                     le32(1) + le32(len(preview_payload)) + le32(0) +
                     preview_payload)

    # Description: 24-byte header + one opaque byte.
    description_payload = b"\x00"
    description_size = 20 + len(description_payload)
    data += (le32(description_size) + bytes(8) + le32(1) +
             le32(len(description_payload)) + le32(0) + description_payload)

    # U1/U2/U3 blocks use the minimum sizes accepted by the audited parser.
    for payload_size in (8, 28, 12):
        data += le32(payload_size) + bytes(payload_size)
    # Empty U4 variant: size DWORD zero, followed directly by directory.
    data += le32(0)

    payloads = [section_payload(section_id) for section_id in SECTION_IDS]
    section_data = b"".join(payloads)
    slots = 100
    directory_size = 36 + slots * 20
    directory = bytearray(directory_size)
    struct.pack_into("<III", directory, 0,
                     directory_size, len(section_data), len(SECTION_IDS))

    arrays = 12 + 20
    uncompressed_at = arrays
    stored_at = uncompressed_at + slots * 4
    ids_at = stored_at + slots * 4
    compression_at = ids_at + slots * 4
    offsets_at = compression_at + slots * 4

    offset = 0
    for index, (section_id, payload) in enumerate(zip(SECTION_IDS, payloads)):
        struct.pack_into("<I", directory, uncompressed_at + index * 4, len(payload))
        struct.pack_into("<I", directory, stored_at + index * 4, len(payload))
        struct.pack_into("<I", directory, ids_at + index * 4, section_id)
        struct.pack_into("<I", directory, compression_at + index * 4, 0)
        struct.pack_into("<I", directory, offsets_at + index * 4, offset)
        offset += len(payload)

    data += directory + section_data
    return bytes(data)


def main() -> int:
    if len(sys.argv) not in (2, 4) or (len(sys.argv) == 4 and sys.argv[2] != "--report"):
        print("usage: test_map_corpus_probe.py PATH_TO_PROBE [--report JSON_PATH]", file=sys.stderr)
        return 2
    probe_path = sys.argv[1]
    report_path = Path(sys.argv[3]) if len(sys.argv) == 4 else None

    with tempfile.TemporaryDirectory(prefix="stronghold-map-probe-") as tmp:
        fixture = Path(tmp) / "typed-sections.map"
        fixture.write_bytes(build_fixture())
        completed = subprocess.run(
            [probe_path, str(fixture)],
            check=False, capture_output=True, text=True,
        )
        if completed.returncode != 0:
            raise AssertionError(
                f"probe failed ({completed.returncode}): {completed.stderr}\n"
                f"stdout={completed.stdout}"
            )
        report = json.loads(completed.stdout)
        assert report["section_count"] == 5
        assert set(report["sections"]) == {str(value) for value in SECTION_IDS}

        expected_widths = {"1001": 2, "1002": 2, "1003": 4, "1036": 2, "1037": 1}
        for section_id, width in expected_widths.items():
            section = report["sections"][section_id]
            assert section["decode_ok"] is True
            assert section["crc_ok"] is True
            assert section["uncompressed_bytes"] == TILE_COUNT * width
            assert section["stats"]["element_width"] == width
            assert section["stats"]["element_count"] == TILE_COUNT

        s1001 = report["sections"]["1001"]["stats"]
        assert s1001["element_width"] == 2
        assert s1001["element_count"] == TILE_COUNT
        assert s1001["min"] == 0 and s1001["max"] == 65535
        assert s1001["distinct_count"] == 3

        s1003 = report["sections"]["1003"]["stats"]
        assert s1003["element_width"] == 4
        assert s1003["max"] == 0xFFFFFFFF
        assert s1003["distinct_count"] == 4

        s1037 = report["sections"]["1037"]["stats"]
        assert s1037["element_width"] == 1
        assert s1037["histogram"][0] == TILE_COUNT // 8
        assert s1037["distinct_count"] == 8

        # The opt-in section-1002 path emits the exact CRC-checked uint16 payload.
        dump_path = Path(tmp) / "section-1002.raw"
        dumped = subprocess.run(
            [sys.argv[1], str(fixture), "--dump-section-1002", str(dump_path)],
            check=False, capture_output=True, text=True,
        )
        if dumped.returncode != 0:
            raise AssertionError(f"section-1002 dump failed: {dumped.stderr}")
        expected = section_payload(1002)
        actual = dump_path.read_bytes()
        assert len(actual) == 160800
        assert actual == expected
        assert hashlib.sha256(actual).hexdigest() == "044683c2ec3e9fbab5ed05fce8e5786cc548e6c4b6edab9415cb8e035991c542"
        assert dumped.stdout == ""
        assert "crc=PASS" in dumped.stderr
        assert "bytes=160800" in dumped.stderr

        # The synthetic fixture deliberately has a non-DCL preview byte. The
        # preview exporter must reject it and never publish partial output.
        preview_path = Path(tmp) / "preview.raw"
        preview = subprocess.run(
            [sys.argv[1], str(fixture), "--dump-preview", str(preview_path)],
            check=False, capture_output=True, text=True,
        )
        assert preview.returncode != 0
        assert preview.stdout == ""
        assert "preview decode/CRC validation failed" in preview.stderr
        assert not preview_path.exists()

    if report_path is not None:
        report_path.parent.mkdir(parents=True, exist_ok=True)
        report_path.write_text(json.dumps({
            "status": "PASS",
            "binary_sha256": hashlib.sha256(Path(probe_path).read_bytes()).hexdigest(),
            "synthetic_sections": list(SECTION_IDS),
            "section_1002_bytes": 160800,
            "section_1002_sha256": "044683c2ec3e9fbab5ed05fce8e5786cc548e6c4b6edab9415cb8e035991c542",
            "preview_invalid_input": "FAIL_CLOSED",
            "partial_preview_output_written": False
        }, indent=2) + "\\n", encoding="utf-8")
    print("PASS: MAP probe parses container, decodes five audited raw sections and emits valid typed JSON")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
