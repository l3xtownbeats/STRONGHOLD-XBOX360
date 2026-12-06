#!/usr/bin/env python3
"""Extract exact PE data referenced by early unresolved Stronghold HD IAT call sites."""
from __future__ import annotations
import argparse
import hashlib
import json
import uuid
from pathlib import Path

EXPECTED_SIZE = 2_787_616
EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
GUIDS = {
    "CoCreateInstance_CLSID": 0x00559300,
    "CoCreateInstance_IID": 0x005592F0,
    "DirectPlayCreate_ServiceProvider": 0x0055933C,
}
STRINGS = {
    "AIL_redist_directory": 0x005591CC,
}
IAT_SLOTS = {
    "SHGetFolderPathA": 0x00552190,
    "RaiseException": 0x0055211C,
    "AIL_set_redist_directory": 0x00552284,
    "AIL_startup": 0x00552288,
    "AIL_waveOutOpen": 0x0055228C,
    "AIL_minimum_sample_buffer_size": 0x00552294,
    "BinkWait": 0x0055226C,
    "BinkDoFrame": 0x00552258,
    "BinkNextFrame": 0x00552268,
    "BinkCopyToBuffer": 0x00552264,
    "CoCreateInstance": 0x0055230C,
    "CoInitialize": 0x00552314,
}

def read_va(pe, va: int, size: int) -> bytes:
    rva = va - pe.OPTIONAL_HEADER.ImageBase
    if rva < 0:
        raise ValueError(f"VA below image base: 0x{va:08X}")
    data = pe.get_data(rva, size)
    if len(data) != size:
        raise ValueError(f"short PE read at 0x{va:08X}: {len(data)} != {size}")
    return data

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("exe", type=Path)
    ap.add_argument("--json-out", type=Path, required=True)
    ap.add_argument("--md-out", type=Path, required=True)
    args = ap.parse_args()

    raw = args.exe.read_bytes()
    actual_hash = hashlib.sha256(raw).hexdigest()
    if len(raw) != EXPECTED_SIZE or actual_hash != EXPECTED_SHA256:
        raise SystemExit(
            f"Unpinned input: {len(raw)} bytes SHA-256 {actual_hash}; "
            f"expected {EXPECTED_SIZE} bytes SHA-256 {EXPECTED_SHA256}"
        )

    try:
        import pefile
    except ImportError as exc:
        raise SystemExit("pefile is required; install tools/requirements-pcrecomp.txt") from exc
    pe = pefile.PE(data=raw, fast_load=False)
    pe.parse_data_directories()
    if pe.FILE_HEADER.Machine != 0x14C or pe.OPTIONAL_HEADER.Magic != 0x10B:
        raise SystemExit("Expected i386 PE32 executable")

    guid_data = {}
    for label, va in GUIDS.items():
        blob = read_va(pe, va, 16)
        parsed = uuid.UUID(bytes_le=blob)
        guid_data[label] = {
            "va": f"0x{va:08X}",
            "bytes_hex": blob.hex(),
            "uuid": str(parsed),
        }

    string_data = {}
    for label, va in STRINGS.items():
        blob = read_va(pe, va, 256)
        raw_string = blob.split(b"\0", 1)[0]
        string_data[label] = {
            "va": f"0x{va:08X}",
            "bytes_hex": raw_string.hex(),
            "decoded_cp1252": raw_string.decode("cp1252", errors="replace"),
        }

    imports = {}
    for descriptor in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
        module = descriptor.dll.decode("ascii", errors="replace")
        for item in descriptor.imports:
            address = int(item.address)
            name = item.name.decode("ascii", errors="replace") if item.name else None
            imports[address] = {
                "module": module,
                "name": name,
                "ordinal": int(item.ordinal) if item.ordinal is not None else None,
            }

    iat_data = {}
    for label, va in IAT_SLOTS.items():
        entry = imports.get(va)
        iat_data[label] = {
            "iat_va": f"0x{va:08X}",
            "resolved_import": entry,
            "present": entry is not None,
        }

    report = {
        "schema_version": 1,
        "source": {
            "filename": args.exe.name,
            "size_bytes": len(raw),
            "sha256": actual_hash,
            "machine": "i386",
            "pe_format": "PE32",
            "image_base": f"0x{pe.OPTIONAL_HEADER.ImageBase:08X}",
        },
        "early_callsite_data": {
            "guids": guid_data,
            "strings": string_data,
            "iat_slots": iat_data,
        },
        "scope": "Static PE data extraction only; no COM object creation, DLL loading or API execution.",
    }
    args.json_out.parent.mkdir(parents=True, exist_ok=True)
    args.md_out.parent.mkdir(parents=True, exist_ok=True)
    args.json_out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    lines = [
        "# Stronghold HD early IAT call-site data",
        "",
        f"Source PE32 SHA-256: {actual_hash}",
        "",
        "## COM GUIDs",
        "",
        "| Role | VA | UUID | Raw bytes |",
        "|---|---|---|---|",
    ]
    for label, item in guid_data.items():
        lines.append(f"| {label} | {item['va']} | {item['uuid']} | {item['bytes_hex']} |")
    lines.extend(["", "## AIL path/string data", "", "| Name | VA | Decoded value |", "|---|---|---|"])
    for label, item in string_data.items():
        lines.append(f"| {label} | {item['va']} | {item['decoded_cp1252']!r} |")
    lines.extend(["", "## IAT slot cross-check", "", "| Call-site label | IAT VA | Module | Import |", "|---|---|---|---|"])
    for label, item in iat_data.items():
        entry = item["resolved_import"]
        if entry:
            imported = entry["name"] or f"ordinal {entry['ordinal']}"
            lines.append(f"| {label} | {item['iat_va']} | {entry['module']} | {imported} |")
        else:
            lines.append(f"| {label} | {item['iat_va']} | MISSING | MISSING |")
    lines.extend([
        "",
        "This is static PE data extraction only. The CLSID/IID values must be identified and the interface/vtable contract understood before any CoCreateInstance implementation. No fake-success COM/HLE behavior is justified by this report.",
        "",
    ])
    args.md_out.write_text("\n".join(lines), encoding="utf-8")
    print(json.dumps(report, indent=2))

if __name__ == "__main__":
    main()
