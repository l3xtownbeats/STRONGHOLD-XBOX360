#!/usr/bin/env python3
"""Audit PE32 imports against registered HLE, clock HLE, and bundled DLL exports."""

from __future__ import annotations

import argparse
import re
import struct
from pathlib import Path

try:
    import pefile
except ImportError:  # Bundled DLL export scanning is optional.
    pefile = None


REGISTRY_REGEX = re.compile(
    rb'\{\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*stronghold_[A-Za-z0-9_]+\s*\}'
)
CLOCK_REGEX = re.compile(
    rb'\{\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*stub_addresses->'
)
ORDINAL_REGISTRY_REGEX = re.compile(
    rb'\{\s*"([^"]+)"\s*,\s*([0-9]+)u?\s*,\s*stronghold_[A-Za-z0-9_]+\s*\}'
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


def parse_imports(data: bytes) -> tuple[set[str], set[tuple[str, int]]]:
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
        return set(), set()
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
    named: set[str] = set()
    ordinal: set[tuple[str, int]] = set()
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
            entry_off = thunk_off + j * 4
            if entry_off + 4 > len(data):
                raise ValueError("truncated import thunk table")
            entry = u32(data, entry_off)
            if entry == 0:
                break
            if entry & 0x80000000:
                ordinal.add((module, entry & 0xFFFF))
                continue
            ibn_off = rva_to_file(data, sections, entry & 0x7FFFFFFF)
            name_off2 = ibn_off + 2
            end2 = data.find(b"\0", name_off2)
            if end2 < 0:
                raise ValueError("unterminated imported symbol")
            symbol = data[name_off2:end2].decode("ascii", "strict").lower()
            named.add(f"{module}!{symbol}")
    return named, ordinal


def parse_name_pairs(path: Path, regex: re.Pattern[bytes]) -> set[str]:
    result = set()
    for module, symbol in regex.findall(path.read_bytes()):
        result.add(f"{module.decode('ascii').lower()}!{symbol.decode('ascii').lower()}")
    return result


def parse_ordinal_pairs(path: Path, regex: re.Pattern[bytes]) -> set[tuple[str, int]]:
    """Read the explicitly registered PE ordinal -> HLE function mapping."""
    return {
        (module.decode("ascii").lower(), int(ordinal))
        for module, ordinal in regex.findall(path.read_bytes())
    }


def parse_bundled_exports(directory: Path | None) -> dict[str, dict[str, set]]:
    result: dict[str, dict[str, set]] = {}
    if directory is None:
        return result
    if pefile is None:
        raise RuntimeError(
            "--bundled-dll-dir requires the optional 'pefile' package"
        )
    for path in directory.rglob("*"):
        if not path.is_file() or path.suffix.lower() != ".dll":
            continue
        pe = pefile.PE(str(path), fast_load=False)
        names: set[str] = set()
        ordinals: set[int] = set()
        export_dir = getattr(pe, "DIRECTORY_ENTRY_EXPORT", None)
        if export_dir is not None:
            for symbol in export_dir.symbols:
                ordinals.add(int(symbol.ordinal))
                if symbol.name:
                    names.add(symbol.name.decode("ascii", "replace").lower())
        result[path.name.lower()] = {"names": names, "ordinals": ordinals}
    return result


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--pe", required=True)
    ap.add_argument("--registry", default="xbox360/win32_hle_registry.c")
    ap.add_argument("--clock-hle", default=None)
    ap.add_argument("--bundled-dll-dir", default=None)
    ap.add_argument("--allow", action="append", default=[])
    args = ap.parse_args()

    imports, ordinal_imports = parse_imports(Path(args.pe).read_bytes())
    registry_path = Path(args.registry)
    registry = parse_name_pairs(registry_path, REGISTRY_REGEX)
    registry_ordinals = parse_ordinal_pairs(
        registry_path, ORDINAL_REGISTRY_REGEX
    )
    clock = (
        parse_name_pairs(Path(args.clock_hle), CLOCK_REGEX)
        if args.clock_hle else set()
    )
    bundled = parse_bundled_exports(
        Path(args.bundled_dll_dir) if args.bundled_dll_dir else None
    )
    allow = {x.lower() for x in args.allow}

    bundled_names = set()
    for item in imports:
        module, symbol = item.split("!", 1)
        exports = bundled.get(module)
        if exports is not None and symbol in exports["names"]:
            bundled_names.add(item)

    bundled_ordinals = set()
    for module, ordinal in ordinal_imports:
        exports = bundled.get(module)
        if exports is not None and ordinal in exports["ordinals"]:
            bundled_ordinals.add((module, ordinal))

    missing = sorted(imports - registry - clock - bundled_names - allow)
    missing_ordinals = sorted(
        ordinal_imports - registry_ordinals - bundled_ordinals
    )

    print(f"PE_NAMED_IMPORTS={len(imports)}")
    print(f"HLE_REGISTRY_NAMES={len(registry)}")
    print(f"CLOCK_HLE_NAMES={len(clock)}")
    print(f"HLE_REGISTRY_ORDINALS={len(registry_ordinals)}")
    print(f"HLE_ORDINAL_RESOLVED={len(ordinal_imports & registry_ordinals)}")
    print(f"BUNDLED_DLLS={len(bundled)}")
    print(f"BUNDLED_NAMED_RESOLVED={len(bundled_names)}")
    print(f"UNRESOLVED_NAMED={len(missing)}")
    for item in missing:
        print(f"UNRESOLVED {item}")
    print(f"PE_ORDINAL_IMPORTS={len(ordinal_imports)}")
    print(f"BUNDLED_ORDINALS_RESOLVED={len(bundled_ordinals)}")
    print(f"UNRESOLVED_ORDINAL={len(missing_ordinals)}")
    for module, ordinal in missing_ordinals:
        print(f"UNRESOLVED_ORDINAL {module}#{ordinal}")

    return 1 if missing or missing_ordinals else 0


if __name__ == "__main__":
    raise SystemExit(main())
