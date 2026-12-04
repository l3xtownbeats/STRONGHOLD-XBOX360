#!/usr/bin/env python3
"""Verify the pinned Russian-localized Stronghold HD sh.tex runtime resource."""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
from pathlib import Path

EXPECTED_SIZE = 201_022
EXPECTED_SHA256 = "f5aead3ae23b6e167af0ddfa1a22abeaa5d5ba57162ae6487701121084ab02ae"
SECTION_COUNT = 249
HEADER_BYTES = 1000
EXPECTED_RECORDS = 2_874
EXPECTED_NONEMPTY = 2_861
EXPECTED_EMPTY = 13
EXPECTED_RUSSIAN = 2_804
EXPECTED_INVARIANT = 57
EXPECTED_TRAILING_BYTES = 7_688
EXPECTED_SECTION_COUNTS_SHA256 = "bce1a87828ead31ac814d3adde69b8ef7423761328ef9a5a3d41b403c11843c5"


def is_cyrillic(ch: str) -> bool:
    value = ord(ch)
    return 0x0400 <= value <= 0x052F or 0xA640 <= value <= 0xA69F


def decode_text(raw: bytes) -> str:
    widened = raw.decode("utf-16le", errors="strict")
    return "".join(
        bytes((ord(ch),)).decode("cp1251", errors="strict")
        if ord(ch) <= 0xFF else ch
        for ch in widened
    )


def verify(path: Path) -> dict[str, object]:
    data = path.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if len(data) != EXPECTED_SIZE or digest != EXPECTED_SHA256:
        raise ValueError(f"source identity mismatch: bytes={len(data)} sha256={digest}")
    offsets = struct.unpack_from("<250I", data, 0)
    max_units = (len(data) - HEADER_BYTES) // 2
    if any(v > max_units for v in offsets):
        raise ValueError("section offset exceeds file")
    if any(offsets[i] > offsets[i + 1] for i in range(SECTION_COUNT)):
        raise ValueError("section offsets are not monotonic")

    records = nonempty = empty = russian = invariant = 0
    free_text = translator_notes = 0
    section_counts: list[int] = []

    for section in range(SECTION_COUNT):
        start = HEADER_BYTES + offsets[section] * 2
        end = HEADER_BYTES + offsets[section + 1] * 2
        cursor = start
        section_end = end - 9 if end >= 9 else 0
        count = 0
        while cursor < section_end:
            terminator = cursor
            while terminator <= end and end - terminator >= 2:
                if data[terminator:terminator + 2] == b"\x00\x00":
                    break
                if end - terminator < 4:
                    break
                terminator += 2
            if terminator > end or end - terminator < 2 or data[terminator:terminator + 2] != b"\x00\x00":
                raise ValueError(f"section {section} record {count}: missing UTF-16 NUL")
            raw = data[cursor:terminator]
            if len(raw) & 1:
                raise ValueError(f"section {section} record {count}: odd UTF-16 length")
            text = decode_text(raw)
            remaining = end - terminator
            if remaining == 2:
                next_offset = end
            elif remaining >= 4:
                next_offset = terminator + 4
            else:
                raise ValueError(f"section {section}: invalid terminator tail {remaining}")
            if text:
                nonempty += 1
                if any(is_cyrillic(ch) for ch in text):
                    russian += 1
                else:
                    invariant += 1
                if text == "Free text line":
                    free_text += 1
                if "translator note" in text.lower():
                    translator_notes += 1
            else:
                empty += 1
            records += 1
            count += 1
            cursor = next_offset
        section_counts.append(count)

    trailing = data[HEADER_BYTES + offsets[-1] * 2:]
    tail_prefix = b"".join(bytes((b, 0)) for b in "Свободная строка".encode("cp1251")) + b"\x00\x00\x00\x00"
    if len(trailing) != EXPECTED_TRAILING_BYTES or not trailing.startswith(tail_prefix):
        raise ValueError("unindexed trailing Russian fallback string is invalid")
    if any(trailing[len(tail_prefix):]):
        raise ValueError("unindexed reserved tail must remain zero-filled")

    counts = (records, nonempty, empty, russian, invariant, free_text, translator_notes)
    expected = (EXPECTED_RECORDS, EXPECTED_NONEMPTY, EXPECTED_EMPTY, EXPECTED_RUSSIAN, EXPECTED_INVARIANT, 0, 0)
    if counts != expected:
        raise ValueError(f"record/translation counts mismatch: got={counts} expected={expected}")
    section_hash = hashlib.sha256(
        b"".join(struct.pack("<I", count) for count in section_counts)
    ).hexdigest()
    if section_hash != EXPECTED_SECTION_COUNTS_SHA256:
        raise ValueError("per-section record counts/order fingerprint mismatch")

    return {
        "status": "PASS", "bytes": len(data), "sha256": digest,
        "sections": SECTION_COUNT, "physical_records": records,
        "nonempty_records": nonempty, "empty_records": empty,
        "russian_cyrillic_records": russian, "invariant_or_brand_records": invariant,
        "untranslated_Free_text_line": free_text,
        "untranslated_translator_note": translator_notes,
        "section_record_counts_sha256": section_hash,
        "preserved_unindexed_tail_bytes": len(trailing),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sh_tex", type=Path)
    args = parser.parse_args()
    try:
        report = verify(args.sh_tex)
    except (OSError, ValueError, UnicodeDecodeError, struct.error) as exc:
        print(json.dumps({"status": "FAIL", "error": str(exc)}, ensure_ascii=False, indent=2))
        return 1
    print(json.dumps(report, ensure_ascii=False, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
