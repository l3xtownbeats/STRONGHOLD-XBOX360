#!/usr/bin/env python3
"""Verify the private 81,526-byte Stronghold HD-structure Russian MLB candidate.

The proprietary MLB payload is supplied locally and is intentionally not
stored in this repository. This verifier pins one independently audited
candidate; it does not replace the separate 80,842-byte candidate verifier.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import struct
from pathlib import Path

EXPECTED_SIZE = 81_526
EXPECTED_SHA256 = "704b2a6272ee38673a7c2c3cd1a9431fb5d303c70ea8591c1360b40c4ad86b55"
EXPECTED_HEADER_WORD = 1000
EXPECTED_RECORDS = 384
EXPECTED_EMPTY = 175
EXPECTED_NONEMPTY = 209
EXPECTED_CYRILLIC = 209
EXPECTED_PADDING = 16
EXPECTED_TEXT_CODE_UNITS = 37_298
RECORD_HEADER_BYTES = 18


def is_cyrillic(character: str) -> bool:
    codepoint = ord(character)
    return (0x0400 <= codepoint <= 0x052F) or (0xA640 <= codepoint <= 0xA69F)


def verify(path: Path) -> dict[str, object]:
    data = path.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if len(data) != EXPECTED_SIZE:
        raise ValueError(f"wrong size: got {len(data)}, expected {EXPECTED_SIZE}")
    if digest != EXPECTED_SHA256:
        raise ValueError(f"SHA-256 mismatch: got {digest}, expected {EXPECTED_SHA256}")
    if len(data) < 2:
        raise ValueError("truncated file header")

    (header_word,) = struct.unpack_from("<H", data, 0)
    if header_word != EXPECTED_HEADER_WORD:
        raise ValueError(f"unexpected header word: {header_word}")

    offset = 2
    empty = 0
    nonempty = 0
    cyrillic = 0
    total_units = 0

    for index in range(EXPECTED_RECORDS):
        if len(data) - offset < RECORD_HEADER_BYTES:
            raise ValueError(f"record {index}: truncated 18-byte header at 0x{offset:x}")

        units = struct.unpack_from("<I", data, offset + 14)[0]
        text_bytes = units * 2
        payload_start = offset + RECORD_HEADER_BYTES
        payload_end = payload_start + text_bytes
        if payload_end > len(data):
            raise ValueError(f"record {index}: text payload exceeds file bounds")

        try:
            text = data[payload_start:payload_end].decode("utf-16le", errors="strict")
        except UnicodeDecodeError as error:
            raise ValueError(f"record {index}: invalid UTF-16LE: {error}") from error

        if units == 0:
            empty += 1
        else:
            nonempty += 1
            total_units += units
            if not any(is_cyrillic(character) for character in text):
                raise ValueError(f"record {index}: non-empty text has no Cyrillic characters")
            cyrillic += 1

        offset = payload_end

    padding = data[offset:]
    if len(padding) != EXPECTED_PADDING or any(padding):
        raise ValueError(
            f"invalid trailing padding: got {len(padding)} bytes; "
            f"expected {EXPECTED_PADDING} all-zero bytes"
        )

    observed = {
        "candidate": "private_2026-12-05_81526_bytes",
        "bytes": len(data),
        "sha256": digest,
        "header_word": header_word,
        "physical_records": EXPECTED_RECORDS,
        "empty_records": empty,
        "nonempty_records": nonempty,
        "nonempty_records_with_cyrillic": cyrillic,
        "text_code_units": total_units,
        "zero_padding_bytes": len(padding),
        "result": "PASS",
    }
    expected = {
        "empty_records": EXPECTED_EMPTY,
        "nonempty_records": EXPECTED_NONEMPTY,
        "nonempty_records_with_cyrillic": EXPECTED_CYRILLIC,
        "text_code_units": EXPECTED_TEXT_CODE_UNITS,
    }
    for key, value in expected.items():
        if observed[key] != value:
            raise ValueError(f"{key}: got {observed[key]}, expected {value}")
    return observed


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mlb", type=Path, help="path to the private 81,526-byte candidate")
    args = parser.parse_args()
    try:
        report = verify(args.mlb)
    except (OSError, ValueError) as error:
        print(json.dumps({"result": "FAIL", "error": str(error)}, ensure_ascii=False, indent=2))
        return 1
    print(json.dumps(report, ensure_ascii=False, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
