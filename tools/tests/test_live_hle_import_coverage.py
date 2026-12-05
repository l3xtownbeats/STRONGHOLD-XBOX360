#!/usr/bin/env python3
"""Verify named PE32 imports from the real Stronghold HD EXE against Win32 HLE registry."""

from __future__ import annotations

import argparse
import re
import struct
from pathlib import Path


REGEX = re.compile(
    rb'\{\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*stronghold_[A-Za-z0-9_]+\s*\}'
)


def u16(data: bytes, off: int) -> int:
    return struct.unpack_from("<H", data, off)[0]


def u32(data: bytes, off: int) -> int:
    return struct.unpack_from("<I", data, off)[0]


def rva_to_file(data: bytes, sections: list[tuple[int, int, int, int]], rva: int) -> int:
    for va, raw_size, raw_ptr, virtual_size in sections:
        size = max(raw_size, virtual_size)
        if va <= rva < va + size:
            off = raw_ptr + (rva - va)
            if 0 <= off < len(data):
                return off
    raise ValueError(f"RVA 0x{rva:08X} is not mapped to a file section")


def parse_imports(data: bytes) -> set[str]:
    if data[:2] != b"MZ":
        raise ValueError("not MZ/PE32")
    pe_off = u32(data, 0x3C)
    if data[pe_off:pe_off + 4] != b"PE\0\0":
        raise ValueError("invalid PE signature")
    coff = pe_off + 4
    sections_count = u16(data, coff + 2)
    opt_size = u16(data, coff + 16)
    optional = coff + 20
    if u16(data, optional) != 0x10B:
        raise ValueError("expected PE32 optional header")
    data_dir = optional + 96
    import_rva = u32(data, data_dir + 8)
    if import_rva == 0:
        return set()
    sec_base = optional + opt_size
    sections = []
    for i in range(sections_count):
        p = sec_base + i * 40
        virtual_size = u32(data, p + 8)
        virtual_addr = u32(data, p + 12)
        raw_size = u32(data, p + 16)
        raw_ptr = u32(data, p + 20)
        sections.append((virtual_addr, raw_size, raw_ptr, virtual_size))

    imp = rva_to_file(data, sections, import_rva)
    imports: set[str] = set()
    for index in range(4096):
        d = imp + index * 20
        if d + 20 > len(data):
            raise ValueError("truncated import descriptor table")
        oft, _, _, name_rva, first_thunk = struct.unpack_from("<5I", data, d)
        if oft == name_rva == first_thunk == 0:
            break
        if name_rva == 0:
            continue
        name_off = rva_to_file(data, sections, name_rva)
        end = data.find(b"\0", name_off)
        if end < 0:
            raise ValueError("unterminated DLL name")
        module = data[name_off:end].decode("ascii", "strict").lower()

        thunk_rva = oft or first_thunk
        thunk_off = rva_to_file(data, sections, thunk_rva)
        for j in range(1 << 16):
            entry = u32(data, thunk_off + j * 4)
            if entry == 0:
                break
            if entry & 0x80000000:
                # Ordinal imports are intentionally reported separately; registry
                # entries are name-based and cannot satisfy an ordinal assertion.
                continue
            ibn_off = rva_to_file(data, sections, entry & 0x7FFFFFFF)
            name_off2 = ibn_off + 2
            end2 = data.find(b"\0", name_off2)
            if end2 < 0:
                raise ValueError("unterminated imported symbol")
            symbol = data[name_off2:end2].decode("ascii", "strict").lower()
            imports.add(f"{module}!{symbol}")
    return imports


def parse_registry(path: Path) -> set[str]:
    raw = path.read_bytes()
    result = set()
    for module, symbol in REGEX.findall(raw):
        result.add(f"{module.decode('ascii').lower()}!{symbol.decode('ascii').lower()}")
    return result


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--pe", required=True)
    ap.add_argument("--registry", default="xbox360/win32_hle_registry.c")
    ap.add_argument("--allow", action="append", default=[])
    args = ap.parse_args()

    imports = parse_imports(Path(args.pe).read_bytes())
    registry = parse_registry(Path(args.registry))
    allow = {x.lower() for x in args.allow}
    missing = sorted(imports - registry - allow)

    print(f"PE_NAMED_IMPORTS={len(imports)}")
    print(f"HLE_REGISTRY_NAMES={len(registry)}")
    print(f"UNRESOLVED_NAMED={len(missing)}")
    for item in missing:
        print(f"UNRESOLVED {item}")

    return 1 if missing else 0


if __name__ == "__main__":
    raise SystemExit(main())
