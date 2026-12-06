#!/usr/bin/env python3
"""Audit MSVC x86 EH3 FuncInfo tables in the locked Stronghold HD PE32.

The report contains addresses, counts and hashes only. It never emits original
machine-code bytes, game data, or executable payloads.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
import sys
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Optional

LOCKED_PE_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
LOCKED_IMAGE_BASE = 0x00400000
LOCKED_HANDLER_VA = 0x00537223
EH3_MAGIC = 0x19930522
FUNC_INFO_BYTES = 36
UNWIND_MAP_ENTRY_BYTES = 8
TRY_BLOCK_ENTRY_BYTES = 20
HANDLER_TYPE_BYTES = 16
IP_TO_STATE_ENTRY_BYTES = 8
MAX_STATES = 128
MAX_TRY_BLOCKS = 64
MAX_CATCHES = 32
MAX_IP_TO_STATE = 2048
MAX_EH_FLAGS = 0x00000003
ESTYPE_LIST_BYTES = 8
TYPE_DESCRIPTOR_MIN_BYTES = 9
EXPECTED_HANDLER_THUNKS = 40


@dataclass(frozen=True)
class Section:
    name: str
    virtual_address: int
    virtual_size: int
    raw_size: int
    raw_offset: int


class AuditError(ValueError):
    pass


def _u16(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 2 > len(data):
        raise AuditError("truncated PE field")
    return struct.unpack_from("<H", data, offset)[0]


def _u32(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 4 > len(data):
        raise AuditError("truncated PE field")
    return struct.unpack_from("<I", data, offset)[0]


def _parse_sections(data: bytes) -> tuple[int, list[Section]]:
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise AuditError("input is not a DOS/PE image")
    pe_offset = _u32(data, 0x3C)
    if pe_offset + 24 > len(data) or data[pe_offset:pe_offset + 4] != b"PE\0\0":
        raise AuditError("PE signature is missing")
    machine = _u16(data, pe_offset + 4)
    section_count = _u16(data, pe_offset + 6)
    optional_size = _u16(data, pe_offset + 20)
    optional = pe_offset + 24
    if machine != 0x014C or _u16(data, optional) != 0x010B:
        raise AuditError("input must be a PE32/i386 executable")
    image_base = _u32(data, optional + 28)
    if image_base != LOCKED_IMAGE_BASE:
        raise AuditError(f"unexpected PE32 ImageBase {image_base:#x}")
    section_table = optional + optional_size
    sections: list[Section] = []
    for index in range(section_count):
        offset = section_table + index * 40
        if offset + 40 > len(data):
            raise AuditError("truncated PE section table")
        name = data[offset:offset + 8].split(b"\0", 1)[0].decode("ascii", "replace")
        sections.append(Section(
            name=name,
            virtual_size=_u32(data, offset + 8),
            virtual_address=_u32(data, offset + 12),
            raw_size=_u32(data, offset + 16),
            raw_offset=_u32(data, offset + 20),
        ))
    required = {section.name for section in sections}
    if not {".text", ".rdata"}.issubset(required):
        raise AuditError("PE must contain .text and .rdata sections")
    return image_base, sections


def _section_for_va(
    image_base: int, sections: list[Section], va: int, size: int, name: Optional[str] = None
) -> Optional[Section]:
    if va < image_base or size < 0:
        return None
    rva = va - image_base
    for section in sections:
        if name is not None and section.name != name:
            continue
        if rva < section.virtual_address:
            continue
        delta = rva - section.virtual_address
        if delta + size <= section.raw_size and section.raw_offset + delta + size <= 2**63:
            return section
    return None


def _read_va(
    data: bytes, image_base: int, sections: list[Section], va: int, size: int,
    name: Optional[str] = None
) -> bytes:
    section = _section_for_va(image_base, sections, va, size, name)
    if section is None:
        label = f" in {name}" if name else ""
        raise AuditError(f"unmapped PE virtual range{label}: {va:#010x}+{size:#x}")
    offset = section.raw_offset + (va - image_base - section.virtual_address)
    if offset + size > len(data):
        raise AuditError("PE raw range exceeds file length")
    return data[offset:offset + size]


def _read_words(
    data: bytes, image_base: int, sections: list[Section],
    va: int, count: int, section_name: str = ".rdata"
) -> list[int]:
    if count <= 0 or count > 1_000_000:
        raise AuditError("invalid metadata DWORD count")
    raw = _read_va(data, image_base, sections, va, count * 4, section_name)
    return list(struct.unpack("<" + "I" * count, raw))


def _or_fields(rows: list[dict[str, int]], key: str) -> int:
    value = 0
    for row in rows:
        value |= int(row.get(key, 0))
    return value


def _is_text_va(image_base: int, sections: list[Section], va: int) -> bool:
    return _section_for_va(image_base, sections, va, 1, ".text") is not None


def _scan_handler_thunks(
    data: bytes, image_base: int, sections: list[Section],
    expected_count: int = EXPECTED_HANDLER_THUNKS
) -> list[tuple[int, int]]:
    text = next(section for section in sections if section.name == ".text")
    raw = _read_va(
        data, image_base, sections,
        image_base + text.virtual_address, text.raw_size, ".text"
    )
    found: list[tuple[int, int]] = []
    for offset in range(max(0, len(raw) - 9)):
        # MSVC's protected thunk loads a FuncInfo VA into EAX then tail-jumps
        # to the common __CxxFrameHandler3-style entry at 0x00537223.
        if raw[offset] != 0xB8 or raw[offset + 5] != 0xE9:
            continue
        func_info_va = struct.unpack_from("<I", raw, offset + 1)[0]
        displacement = struct.unpack_from("<i", raw, offset + 6)[0]
        jmp_va = image_base + text.virtual_address + offset + 5
        destination = jmp_va + 5 + displacement
        if destination == LOCKED_HANDLER_VA:
            thunk_va = jmp_va
            if _section_for_va(image_base, sections, func_info_va, FUNC_INFO_BYTES, ".rdata"):
                found.append((thunk_va, func_info_va))
            else:
                raise AuditError(
                    f"handler thunk {thunk_va:#010x} references non-.rdata FuncInfo "
                    f"{func_info_va:#010x}"
                )
    found.sort()
    if len(found) != expected_count:
        raise AuditError(
            f"expected {expected_count} common-handler thunks, found {len(found)}"
        )
    if len({func_info for _, func_info in found}) != len(found):
        raise AuditError("handler thunks do not have unique FuncInfo descriptors")
    return found


def _audit_func_info(
    data: bytes, image_base: int, sections: list[Section], va: int
) -> dict[str, int]:
    words = _read_words(data, image_base, sections, va, 9, ".rdata")
    (magic, max_state_raw, unwind_va, try_count, try_va, ip_count,
     ip_va, estype_list_va, eh_flags) = words
    if magic != EH3_MAGIC:
        raise AuditError(f"FuncInfo {va:#010x} has unsupported magic {magic:#010x}")
    max_state = struct.unpack("<i", struct.pack("<I", max_state_raw))[0]
    if max_state < -1 or max_state > MAX_STATES:
        raise AuditError(f"FuncInfo {va:#010x} maxState out of range: {max_state}")
    if try_count > MAX_TRY_BLOCKS or ip_count > MAX_IP_TO_STATE:
        raise AuditError(f"FuncInfo {va:#010x} count exceeds parser limits")
    if ip_count != 0 or ip_va != 0:
        raise AuditError(f"FuncInfo {va:#010x} has an IP-to-state map, reserved on x86")
    if eh_flags & ~MAX_EH_FLAGS:
        raise AuditError(f"FuncInfo {va:#010x} EHFlags contain unsupported bits: {eh_flags:#x}")

    # VC8 x86 FuncInfo is 9 DWORDs (36 bytes); maxState is the number of
    # UnwindMap entries, not a zero-based final index.
    unwind_count = max(max_state, 0)
    if unwind_count == 0:
        if unwind_va != 0:
            raise AuditError(f"FuncInfo {va:#010x} has an unexpected empty UnwindMap pointer")
    else:
        unwind = _read_words(
            data, image_base, sections, unwind_va,
            unwind_count * 2, ".rdata"
        )
        for index in range(unwind_count):
            to_state = struct.unpack("<i", struct.pack("<I", unwind[index * 2]))[0]
            action = unwind[index * 2 + 1]
            if to_state < -1 or to_state > max_state:
                raise AuditError(
                    f"FuncInfo {va:#010x} UnwindMap[{index}] has invalid toState {to_state}"
                )
            if action and not _is_text_va(image_base, sections, action):
                raise AuditError(
                    f"FuncInfo {va:#010x} UnwindMap[{index}] action is not .text: {action:#x}"
                )

    total_catches = 0
    if try_count == 0:
        if try_va != 0:
            raise AuditError(f"FuncInfo {va:#010x} has an unexpected empty TryBlockMap pointer")
    else:
        try_words = _read_words(
            data, image_base, sections, try_va, try_count * 5, ".rdata"
        )
        for index in range(try_count):
            low, high, catch_high, catch_count, handlers_va = try_words[index * 5:index * 5 + 5]
            low, high, catch_high = [
                struct.unpack("<i", struct.pack("<I", x))[0]
                for x in (low, high, catch_high)
            ]
            if not (0 <= low <= high <= max_state and high <= catch_high <= max_state):
                raise AuditError(
                    f"FuncInfo {va:#010x} TryBlockMap[{index}] state interval is invalid"
                )
            if catch_count < 1 or catch_count > MAX_CATCHES:
                raise AuditError(
                    f"FuncInfo {va:#010x} TryBlockMap[{index}] catch count is invalid"
                )
            handlers = _read_words(
                data, image_base, sections, handlers_va, catch_count * 4, ".rdata"
            )
            for catch_index in range(catch_count):
                type_descriptor = handlers[catch_index * 4 + 1]
                handler = handlers[catch_index * 4 + 3]
                if type_descriptor and _section_for_va(
                    image_base, sections, type_descriptor,
                    TYPE_DESCRIPTOR_MIN_BYTES, ".rdata"
                ) is None:
                    raise AuditError(
                        f"FuncInfo {va:#010x} HandlerType type descriptor is not .rdata"
                    )
                if not _is_text_va(image_base, sections, handler):
                    raise AuditError(
                        f"FuncInfo {va:#010x} HandlerType catch funclet is not .text"
                    )
            total_catches += catch_count

    # pESTypeList is an optional {signed nCount, HandlerType*} pair at +0x1C.
    estype_count = 0
    if estype_list_va != 0:
        estype_words = _read_words(
            data, image_base, sections, estype_list_va, 2, ".rdata"
        )
        estype_count_raw, estype_array_va = estype_words
        estype_count = struct.unpack("<i", struct.pack("<I", estype_count_raw))[0]
        if estype_count < 0 or estype_count > MAX_CATCHES:
            raise AuditError(f"FuncInfo {va:#010x} ESTypeList count is invalid")
        if estype_count == 0:
            if estype_array_va != 0:
                raise AuditError(f"FuncInfo {va:#010x} empty ESTypeList has a non-null array")
        else:
            estype_handlers = _read_words(
                data, image_base, sections, estype_array_va,
                estype_count * 4, ".rdata"
            )
            for index in range(estype_count):
                type_descriptor = estype_handlers[index * 4 + 1]
                if type_descriptor == 0 or _section_for_va(
                    image_base, sections, type_descriptor,
                    TYPE_DESCRIPTOR_MIN_BYTES, ".rdata"
                ) is None:
                    raise AuditError(
                        f"FuncInfo {va:#010x} ESTypeList contains an invalid TypeDescriptor"
                    )

    return {
        "func_info_va": va,
        "magic": magic,
        "max_state": max_state,
        "unwind_map_count": unwind_count,
        "try_block_count": try_count,
        "ip_to_state_count": ip_count,
        "estype_list_guest_va": estype_list_va,
        "estype_list_count": estype_count,
        "eh_flags": eh_flags,
        "catch_handler_count": total_catches,
    }


def _or_fields(rows: list[dict[str, int]], field: str) -> int:
    """Bitwise-OR a bounded scalar field across parsed metadata records."""
    value = 0
    for row in rows:
        value |= int(row[field])
    return value


def audit_pe32(
    data: bytes,
    expected_sha256: Optional[str] = LOCKED_PE_SHA256,
    expected_handler_thunks: int = EXPECTED_HANDLER_THUNKS,
) -> dict[str, object]:
    digest = hashlib.sha256(data).hexdigest()
    if expected_sha256 is not None and digest != expected_sha256:
        raise AuditError(f"Stronghold.exe SHA-256 mismatch: expected {expected_sha256}, got {digest}")
    image_base, sections = _parse_sections(data)
    thunks = _scan_handler_thunks(
        data, image_base, sections, expected_count=expected_handler_thunks
    )
    descriptors = [
        _audit_func_info(data, image_base, sections, func_info)
        for _, func_info in thunks
    ]
    max_state = max(item["max_state"] for item in descriptors)
    return {
        "schema": 1,
        "source_sha256": digest,
        "image_base": image_base,
        "common_handler_va": LOCKED_HANDLER_VA,
        "handler_thunk_count": len(thunks),
        "unique_func_info_count": len({item["func_info_va"] for item in descriptors}),
        "func_info_count": len(descriptors),
        "max_state_observed": max_state,
        "unwind_map_entry_count": sum(item["unwind_map_count"] for item in descriptors),
        "try_block_count": sum(item["try_block_count"] for item in descriptors),
        "catch_handler_count": sum(item["catch_handler_count"] for item in descriptors),
        "ip_to_state_entry_count": sum(item["ip_to_state_count"] for item in descriptors),
        "estype_list_count": sum(item["estype_list_count"] for item in descriptors),
        "eh_flags_or": 0 if not descriptors else _or_fields(descriptors, "eh_flags"),
        "layout": {
            "magic": EH3_MAGIC,
            "func_info_bytes": FUNC_INFO_BYTES,
            "estype_list_offset": 0x1C,
            "eh_flags_offset": 0x20,
            "eh_flags_allowed_mask": MAX_EH_FLAGS,
            "unwind_map_entry_bytes": UNWIND_MAP_ENTRY_BYTES,
            "try_block_entry_bytes": TRY_BLOCK_ENTRY_BYTES,
            "handler_type_bytes": HANDLER_TYPE_BYTES,
            "ip_to_state_entry_bytes": IP_TO_STATE_ENTRY_BYTES,
            "max_state_is_unwind_map_entry_count": True,
        },
        "descriptors": descriptors,
        "acceptance": "STATIC_METADATA_VALIDATION_ONLY_NO_HANDLER_EXECUTION_OR_RUNTIME_BINDING",
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    try:
        report = audit_pe32(args.executable.read_bytes())
    except (OSError, AuditError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2
    rendered = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(rendered, encoding="utf-8")
    else:
        sys.stdout.write(rendered)
    print(json.dumps({key: report[key] for key in (
        "handler_thunk_count", "unique_func_info_count", "max_state_observed",
        "unwind_map_entry_count", "try_block_count", "catch_handler_count",
        "ip_to_state_entry_count", "acceptance"
    )}, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
