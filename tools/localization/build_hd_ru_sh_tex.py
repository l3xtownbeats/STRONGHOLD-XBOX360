#!/usr/bin/env python3
"""Build the selected Russian Stronghold HD sh.tex from its pinned source."""
from __future__ import annotations
import argparse
import hashlib
import json
import struct
from pathlib import Path

SOURCE_SIZE = 201_000
SOURCE_SHA256 = "d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e"
OUTPUT_SIZE = 201_022
OUTPUT_SHA256 = "f5aead3ae23b6e167af0ddfa1a22abeaa5d5ba57162ae6487701121084ab02ae"
HEADER_BYTES = 1000
SECTIONS = 249
REPLACEMENTS = {
    "Free text line": "Свободная строка",
    "(Extra drunk messages) - translator note could just replace all the drunk 32 terms below with just 'drunk'":
        "Дополнительные реплики пьяных",
}
ORPHAN_SOURCE = "Free text line"
ORPHAN_RUSSIAN = "Свободная строка"


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def decode_widened(raw: bytes) -> str:
    decoded = raw.decode("utf-16le", errors="strict")
    return "".join(
        bytes((ord(ch),)).decode("cp1251", errors="strict")
        if ord(ch) <= 0xFF else ch
        for ch in decoded
    )


def parse_one_section(data: bytes, section: int, start: int, end: int):
    cursor = start
    section_end = end - 9 if end >= 9 else 0
    records = []
    while cursor < section_end:
        terminator = cursor
        while terminator <= end and end - terminator >= 2:
            if data[terminator:terminator + 2] == b"\x00\x00":
                break
            if end - terminator < 4:
                break
            terminator += 2
        if (terminator > end or end - terminator < 2 or
                data[terminator:terminator + 2] != b"\x00\x00"):
            raise ValueError(f"section {section}, record {len(records)}: no UTF-16 NUL")
        raw_text = data[cursor:terminator]
        if len(raw_text) & 1:
            raise ValueError(f"section {section}: odd UTF-16 text length")
        text = raw_text.decode("utf-16le", errors="strict")
        remaining = end - terminator
        if remaining == 2:
            next_offset = end
        elif remaining >= 4:
            next_offset = terminator + 4
        else:
            raise ValueError(f"section {section}: invalid terminator tail")
        records.append((text, data[terminator:next_offset]))
        cursor = next_offset
    return records, data[cursor:end]


def build(source: bytes):
    if len(source) != SOURCE_SIZE or sha256(source) != SOURCE_SHA256:
        raise ValueError("input sh.tex does not match the pinned Stronghold HD source")
    offsets = struct.unpack_from("<250I", source, 0)
    max_units = (len(source) - HEADER_BYTES) // 2
    if any(v > max_units for v in offsets) or any(offsets[i] > offsets[i+1] for i in range(SECTIONS)):
        raise ValueError("invalid 250-entry section offset table")

    file_tail = source[HEADER_BYTES + offsets[-1] * 2:]
    orphan_prefix = ORPHAN_SOURCE.encode("utf-16le") + b"\x00\x00\x00\x00"
    if not file_tail.startswith(orphan_prefix) or any(file_tail[len(orphan_prefix):]):
        raise ValueError("unindexed trailing fallback does not match the pinned source")
    orphan_bytes = b"".join(bytes((b, 0)) for b in ORPHAN_RUSSIAN.encode("cp1251"))
    localized_tail = orphan_bytes + b"\x00\x00\x00\x00"
    localized_tail += bytes(len(file_tail) - len(localized_tail))

    new_sections = []
    new_offsets = [0]
    changed = []
    total = nonempty = russian = invariant = source_russian = 0

    for section in range(SECTIONS):
        start = HEADER_BYTES + offsets[section] * 2
        end = HEADER_BYTES + offsets[section+1] * 2
        records, tail = parse_one_section(source, section, start, end)
        out = bytearray()
        for index, (text, terminator) in enumerate(records):
            if text:
                nonempty += 1
                source_decoded = decode_widened(text.encode("utf-16le"))
                if any((0x0400 <= ord(ch) <= 0x052F) or (0xA640 <= ord(ch) <= 0xA69F) for ch in source_decoded):
                    source_russian += 1
            replacement = REPLACEMENTS.get(text)
            if replacement is not None:
                encoded = replacement.encode("cp1251", errors="strict")
                raw_text = b"".join(bytes((b, 0)) for b in encoded)
                changed.append({"section": section, "record": index, "source": text, "replacement": replacement})
            else:
                raw_text = text.encode("utf-16le")
            decoded = decode_widened(raw_text)
            if decoded:
                if any((0x0400 <= ord(ch) <= 0x052F) or (0xA640 <= ord(ch) <= 0xA69F) for ch in decoded):
                    russian += 1
                else:
                    invariant += 1
            out.extend(raw_text)
            out.extend(terminator)
            total += 1
        out.extend(tail)
        if len(out) & 1:
            raise ValueError(f"section {section} is not WORD-aligned")
        new_sections.append(bytes(out))
        new_offsets.append(new_offsets[-1] + len(out)//2)

    if len(changed) != 45 or total != 2874 or nonempty != 2861:
        raise ValueError("unexpected record or replacement count")
    if source_russian != 2759 or russian != 2804 or invariant != 57:
        raise ValueError("unexpected Russian/invariant coverage")
    header = bytearray(source[:HEADER_BYTES])
    struct.pack_into("<250I", header, 0, *new_offsets)
    output = bytes(header) + b"".join(new_sections) + localized_tail
    if len(output) != OUTPUT_SIZE or sha256(output) != OUTPUT_SHA256:
        raise ValueError(f"built output hash mismatch: bytes={len(output)} sha256={sha256(output)}")
    report = {
        "status": "PASS",
        "source_bytes": len(source),
        "source_sha256": sha256(source),
        "output_bytes": len(output),
        "output_sha256": sha256(output),
        "sections": SECTIONS,
        "physical_records": total,
        "nonempty_records": nonempty,
        "empty_records": total - nonempty,
        "source_russian_records": source_russian,
        "output_russian_records": russian,
        "invariant_or_brand_records": invariant,
        "replacements": changed,
        "unindexed_tail": {
            "output_start_offset": HEADER_BYTES + new_offsets[-1] * 2,
            "source": ORPHAN_SOURCE,
            "replacement": ORPHAN_RUSSIAN,
            "tail_bytes_preserved": len(file_tail),
        },
    }
    return output, report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--audit", type=Path)
    args = parser.parse_args()
    try:
        output, report = build(args.source.read_bytes())
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_bytes(output)
        if args.audit:
            args.audit.parent.mkdir(parents=True, exist_ok=True)
            args.audit.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    except (OSError, ValueError, UnicodeDecodeError, struct.error) as error:
        print(json.dumps({"status": "FAIL", "error": str(error)}, ensure_ascii=False, indent=2))
        return 1
    print(json.dumps(report, ensure_ascii=False, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
