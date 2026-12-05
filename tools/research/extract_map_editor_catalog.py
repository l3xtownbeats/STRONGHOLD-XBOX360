#!/usr/bin/env python3
"""Extract named map-editor controls from a pinned original Stronghold PE32.

The three DWORDs preceding each string pointer are emitted as opaque data.
This tool does not interpret them or map editor labels to MAP section IDs.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

EXPECTED_SHA256 = "03ab4f6078420f0e659e3ba30b030fe5cdd000ec1469ff11f104e05711bd79bd"
MACHINE_I386 = 0x014C
PE32_MAGIC = 0x010B


def u16(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 2 > len(data):
        raise ValueError("truncated PE field")
    return struct.unpack_from("<H", data, offset)[0]


def u32(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 4 > len(data):
        raise ValueError("truncated PE field")
    return struct.unpack_from("<I", data, offset)[0]


def parse_pe_sections(data: bytes):
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise ValueError("not a DOS/PE image")
    pe = u32(data, 0x3C)
    if pe + 24 > len(data) or data[pe:pe + 4] != b"PE\\0\\0":
        raise ValueError("invalid PE signature or truncated COFF header")
    machine = u16(data, pe + 4)
    count = u16(data, pe + 6)
    optional_size = u16(data, pe + 20)
    optional = pe + 24
    if machine != MACHINE_I386:
        raise ValueError(f"expected i386 PE, got 0x{machine:04x}")
    if optional_size < 60 or optional + optional_size > len(data):
        raise ValueError("truncated optional header")
    if u16(data, optional) != PE32_MAGIC:
        raise ValueError("expected PE32 optional header")
    image_base = u32(data, optional + 28)
    table = optional + optional_size
    if table + count * 40 > len(data):
        raise ValueError("truncated section table")
    sections = {}
    for i in range(count):
        at = table + i * 40
        name = data[at:at + 8].split(b"\\0", 1)[0].decode("ascii", "replace")
        sec = {
            "virtual_address": u32(data, at + 12),
            "raw_size": u32(data, at + 16),
            "raw_offset": u32(data, at + 20),
        }
        start, end = sec["raw_offset"], sec["raw_offset"] + sec["raw_size"]
        if start > len(data) or end > len(data):
            raise ValueError(f"section {name} raw range outside file")
        if name in sections:
            raise ValueError(f"duplicate PE section {name}")
        sections[name] = sec
    for name in (".rdata", ".data"):
        if name not in sections:
            raise ValueError(f"missing {name} section")
    return machine, image_base, sections


def extract_catalog(data: bytes) -> dict:
    machine, image_base, sections = parse_pe_sections(data)
    rd, ds = sections[".rdata"], sections[".data"]
    r0, r1 = rd["raw_offset"], rd["raw_offset"] + rd["raw_size"]
    d0, d1 = ds["raw_offset"], ds["raw_offset"] + ds["raw_size"]
    data_section = data[d0:d1]
    records, seen_names = [], set()

    for match in re.finditer(rb"UC_MAP_[A-Z0-9_]+\\x00", data[r0:r1]):
        name = match.group()[:-1].decode("ascii")
        if name in seen_names:
            raise ValueError(f"duplicate label {name}")
        seen_names.add(name)
        rva = rd["virtual_address"] + match.start()
        va = image_base + rva
        pointer = struct.pack("<I", va)
        refs = [m.start() for m in re.finditer(re.escape(pointer), data_section)]
        if len(refs) != 1:
            raise ValueError(f"{name}: expected one .data pointer, found {len(refs)}")
        slot = refs[0]
        if slot < 12:
            raise ValueError(f"{name}: missing preceding metadata words")
        opaque = struct.unpack_from("<3I", data_section, slot - 12)
        records.append({
            "name": name,
            "string_va": f"0x{va:08x}",
            "pointer_slot_va": f"0x{image_base + ds['virtual_address'] + slot:08x}",
            "opaque_preceding_u32": [f"0x{x:08x}" for x in opaque],
        })

    if not records:
        raise ValueError("no UC_MAP_* labels found")
    return {
        "schema_version": 1,
        "source_sha256": hashlib.sha256(data).hexdigest(),
        "pe": {"machine": f"0x{machine:04x}", "image_base": f"0x{image_base:08x}"},
        "section_names": sorted(sections),
        "record_count": len(records),
        "records": records,
        "interpretation": {
            "label_scope": "original Stronghold executable map-editor labels",
            "opaque_fields": "three preceding DWORDs captured without semantic interpretation",
            "map_section_mapping": "NOT ESTABLISHED",
            "gameplay_runtime_binding": "NOT ESTABLISHED",
        },
    }


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("executable", type=Path)
    ap.add_argument("--output", type=Path)
    ap.add_argument("--allow-unpinned", action="store_true",
                    help="allow another PE hash for controlled research")
    args = ap.parse_args(argv)
    data = args.executable.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if digest != EXPECTED_SHA256 and not args.allow_unpinned:
        print(f"FAIL: SHA-256 {digest} != pinned {EXPECTED_SHA256}", file=sys.stderr)
        return 2
    try:
        report = extract_catalog(data)
    except (ValueError, struct.error) as exc:
        print(f"FAIL: {exc}", file=sys.stderr)
        return 1
    report["source_sha256_pinned"] = digest == EXPECTED_SHA256
    rendered = json.dumps(report, ensure_ascii=False, indent=2) + "\\n"
    if args.output:
        args.output.write_text(rendered, encoding="utf-8")
    else:
        sys.stdout.write(rendered)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
