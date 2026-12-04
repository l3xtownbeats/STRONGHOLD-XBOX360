#!/usr/bin/env python3
"""Verify the selected private Stronghold HD Russian sh.tex source.

The proprietary game resource is supplied locally by the project owner and is
not committed to the public repository. This verifier pins its SHA-256 and
checks the same 249-section / CP1251-widened layout consumed by game/tex_reader.c.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
from pathlib import Path

EXPECTED_SIZE = 201_000
EXPECTED_SHA256 = "d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e"
SECTION_COUNT = 249
OFFSET_COUNT = SECTION_COUNT + 1
HEADER_BYTES = OFFSET_COUNT * 4
EXPECTED_RECORDS = 2_874
EXPECTED_NONEMPTY = 2_861
EXPECTED_EMPTY = 13
EXPECTED_CP1251_RUSSIAN_RECORDS = 2_759
EXPECTED_CP1251_RUSSIAN_UNITS = 74_707
EXPECTED_RUSSIAN_SECTIONS = 204
EXPECTED_SINGLE_NUL_SECTIONS = 15


def is_cyrillic(character: str) -> bool:
    value = ord(character)
    return 0x0400 <= value <= 0x052F or 0xA640 <= value <= 0xA69F


def parse(path: Path) -> dict[str, object]:
    data = path.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if len(data) != EXPECTED_SIZE:
        raise ValueError(f"wrong size: got {len(data)}, expected {EXPECTED_SIZE}")
    if digest != EXPECTED_SHA256:
        raise ValueError(f"SHA-256 mismatch: got {digest}, expected {EXPECTED_SHA256}")
    if len(data) < HEADER_BYTES:
        raise ValueError("truncated 250-entry offset table")

    offsets = struct.unpack_from("<" + "I" * OFFSET_COUNT, data, 0)
    max_units = (len(data) - HEADER_BYTES) // 2
    if any(value > max_units for value in offsets):
        raise ValueError("an offset points beyond the resource")
    if any(offsets[index] > offsets[index + 1] for index in range(SECTION_COUNT)):
        raise ValueError("section offsets are not monotonic")

    total_records = 0
    nonempty_records = 0
    empty_records = 0
    native_cyrillic_records = 0
    widened_cyrillic_records = 0
    widened_cyrillic_units = 0
    russian_sections: set[int] = set()
    single_nul_sections: set[int] = set()
    samples: list[dict[str, object]] = []

    for section in range(SECTION_COUNT):
        start = HEADER_BYTES + offsets[section] * 2
        raw_end = HEADER_BYTES + offsets[section + 1] * 2
        if start > raw_end or raw_end > len(data):
            raise ValueError(f"section {section}: invalid byte bounds")

        section_end = raw_end - 9 if raw_end >= 9 else 0
        cursor = start
        section_records = 0
        while cursor < section_end:
            terminator = cursor
            found = False
            while terminator <= raw_end and raw_end - terminator >= 2:
                if data[terminator:terminator + 2] == b"\\0\\0":
                    found = True
                    break
                if raw_end - terminator < 4:
                    break
                terminator += 2
            if not found:
                raise ValueError(
                    f"section {section}, record {section_records}: missing UTF-16 NUL"
                )

            text_bytes = terminator - cursor
            if text_bytes & 1:
                raise ValueError(f"section {section}: odd-length UTF-16 string")
            try:
                text = data[cursor:terminator].decode("utf-16le", errors="strict")
            except UnicodeDecodeError as error:
                raise ValueError(
                    f"section {section}, record {section_records}: invalid UTF-16LE: {error}"
                ) from error

            remaining = raw_end - terminator
            if remaining == 2:
                next_offset = raw_end
                single_nul_sections.add(section)
            elif remaining >= 4:
                next_offset = terminator + 4
            else:
                raise ValueError(
                    f"section {section}: invalid post-terminator bytes ({remaining})"
                )
            if next_offset <= cursor:
                raise ValueError(f"section {section}: parser made no progress")

            if text:
                nonempty_records += 1
                native_has_cyrillic = any(is_cyrillic(ch) for ch in text)
                widened_has_cyrillic = False
                converted = []
                for character in text:
                    value = ord(character)
                    if value <= 0xFF:
                        cp1251_char = bytes([value]).decode("cp1251", errors="replace")
                        converted.append(cp1251_char)
                        if is_cyrillic(cp1251_char):
                            widened_has_cyrillic = True
                            widened_cyrillic_units += 1
                    else:
                        converted.append(character)
                if native_has_cyrillic:
                    native_cyrillic_records += 1
                if widened_has_cyrillic:
                    widened_cyrillic_records += 1
                    russian_sections.add(section)
                    if len(samples) < 10:
                        samples.append({
                            "section": section,
                            "record": section_records,
                            "text": "".join(converted)[:120],
                        })
            else:
                empty_records += 1

            total_records += 1
            section_records += 1
            cursor = next_offset

    encoding = (
        "CP1251_WIDENED"
        if widened_cyrillic_records >= 8
        and widened_cyrillic_units >= 32
        and widened_cyrillic_records > native_cyrillic_records * 4
        else "UTF16LE"
    )
    observed = {
        "bytes": len(data),
        "sha256": digest,
        "sections": SECTION_COUNT,
        "physical_records": total_records,
        "nonempty_records": nonempty_records,
        "empty_records": empty_records,
        "encoding_detected": encoding,
        "native_unicode_cyrillic_records": native_cyrillic_records,
        "cp1251_widened_cyrillic_records": widened_cyrillic_records,
        "cp1251_widened_cyrillic_units": widened_cyrillic_units,
        "sections_with_russian_text": len(russian_sections),
        "terminal_single_nul_sections": len(single_nul_sections),
        "terminal_single_nul_section_ids": sorted(single_nul_sections),
        "sample_russian_strings": samples,
        "result": "PASS",
    }
    expected = {
        "physical_records": EXPECTED_RECORDS,
        "nonempty_records": EXPECTED_NONEMPTY,
        "empty_records": EXPECTED_EMPTY,
        "encoding_detected": "CP1251_WIDENED",
        "native_unicode_cyrillic_records": 0,
        "cp1251_widened_cyrillic_records": EXPECTED_CP1251_RUSSIAN_RECORDS,
        "cp1251_widened_cyrillic_units": EXPECTED_CP1251_RUSSIAN_UNITS,
        "sections_with_russian_text": EXPECTED_RUSSIAN_SECTIONS,
        "terminal_single_nul_sections": EXPECTED_SINGLE_NUL_SECTIONS,
    }
    for key, value in expected.items():
        if observed[key] != value:
            raise ValueError(f"{key}: got {observed[key]!r}, expected {value!r}")
    return observed


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sh_tex", type=Path, help="path to the private HD sh.tex")
    args = parser.parse_args()
    try:
        report = parse(args.sh_tex)
    except (OSError, ValueError) as error:
        print(json.dumps({"result": "FAIL", "error": str(error)}, ensure_ascii=False, indent=2))
        return 1
    print(json.dumps(report, ensure_ascii=False, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
