#!/usr/bin/env python3
"""Recover the Stronghold 1 GM1 filename registry from its executable.

This scanner derives the registry from original executable bytes and a local
GM1 directory. It does not import Crusader executable addresses or the
Crusader-specific 1000-byte registry layout.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import re
import struct
from pathlib import Path

STRIDE = 80
NAME_BYTES = 64
MAX_SLOTS = 256
NULL_NAMES = {"", "null", "tile_null"}
NAME_RE = re.compile(r"^[A-Za-z0-9_. -]{1,63}$")


def gm1_counts(gm_dir: Path) -> dict[str, tuple[int, str]]:
    found: dict[str, tuple[int, str]] = {}
    for path in sorted(gm_dir.glob("*.gm1"), key=lambda p: p.name.lower()):
        raw = path.read_bytes()
        if len(raw) < 24:
            raise ValueError(f"truncated GM1 header: {path.name}")
        count = struct.unpack_from("<I", raw, 12)[0]
        if count > 100_000:
            raise ValueError(f"implausible GM1 entry count: {path.name}")
        key = path.stem.lower()
        if key in found:
            raise ValueError(f"duplicate case-insensitive GM1 name: {path.name}")
        found[key] = (count, hashlib.sha256(raw).hexdigest())
    if not found:
        raise ValueError(f"no .gm1 files found in {gm_dir}")
    return found


def read_slot_name(exe: bytes, offset: int) -> str | None:
    if offset < 0 or offset + NAME_BYTES > len(exe):
        return None
    field = exe[offset:offset + NAME_BYTES]
    nul = field.find(b"\0")
    if nul < 0:
        return None
    try:
        name = field[:nul].decode("ascii")
    except UnicodeDecodeError:
        return None
    if not NAME_RE.fullmatch(name):
        return None
    return name


def find_table_residue(exe: bytes, known_names: set[str]) -> tuple[int, dict[int, str]]:
    """Find the strongest 80-byte-aligned run of known GM1 filenames."""
    candidates: dict[int, dict[int, str]] = {}
    exe_lower = exe.lower()
    for name in known_names:
        needle = name.lower().encode("ascii") + b"\0"
        start = 0
        while True:
            at = exe_lower.find(needle, start)
            if at < 0:
                break
            found_name = read_slot_name(exe, at)
            if found_name is not None and found_name.lower() == name.lower():
                residue = at % STRIDE
                slot = at // STRIDE
                candidates.setdefault(residue, {})[slot] = found_name
            start = at + 1
    ranked = sorted(
        candidates.items(),
        key=lambda item: (len(set(v.lower() for v in item[1].values())), len(item[1])),
        reverse=True,
    )
    if not ranked or len(set(v.lower() for v in ranked[0][1].values())) < 4:
        raise ValueError("could not find an 80-byte GM filename registry (need at least 4 known names)")
    best_residue, best_slots = ranked[0]
    best_score = (len(set(v.lower() for v in best_slots.values())), len(best_slots))
    if len(ranked) > 1:
        second_score = (len(set(v.lower() for v in ranked[1][1].values())), len(ranked[1][1]))
        if second_score == best_score:
            raise ValueError("ambiguous 80-byte GM filename registry: multiple alignments have equal evidence")
    return best_residue, best_slots


def extract_layout(exe_path: Path, gm_dir: Path) -> dict[str, object]:
    exe = exe_path.read_bytes()
    known = gm1_counts(gm_dir)
    residue, hits = find_table_residue(exe, set(known))
    min_slot = min(hits)
    max_slot = max(hits)

    # Extend backward only through a known GM1 name or an explicit null slot.
    start_slot = min_slot
    for _ in range(MAX_SLOTS):
        previous = start_slot - 1
        name = read_slot_name(exe, residue + previous * STRIDE)
        if name is None or (name.lower() not in known and name.lower() not in NULL_NAMES):
            break
        start_slot = previous

    slots: list[dict[str, object]] = []
    total = 0
    for relative_slot in range(MAX_SLOTS):
        absolute_slot = start_slot + relative_slot
        offset = residue + absolute_slot * STRIDE
        name = read_slot_name(exe, offset)
        if name is None:
            if absolute_slot > max_slot:
                break
            raise ValueError(f"invalid registry record inside recovered table at file offset 0x{offset:x}")
        is_null = name.lower() in NULL_NAMES
        info = known.get(name.lower())
        if info is None:
            count = 0
            digest = None
            present = False
        else:
            count, digest = info
            present = True
        slots.append({
            "slot_index": relative_slot,
            "executable_slot": absolute_slot,
            "file_offset": offset,
            "name": name,
            "gm1_present": present,
            "entry_count": count,
            "first_picture": total,
            "last_picture_exclusive": total + count,
            "source_sha256": digest,
            "placeholder": is_null,
        })
        total += count
        if name.lower() == "null" and absolute_slot > max_slot:
            break
    else:
        raise ValueError(f"GM1 registry exceeded {MAX_SLOTS} records")

    missing = [str(slot["name"]) for slot in slots if not slot["gm1_present"] and not slot["placeholder"]]
    registered = {
        str(slot["name"]).lower()
        for slot in slots
        if not slot["placeholder"] and slot["gm1_present"]
    }
    unregistered = sorted(name for name in known if name not in registered)
    matched_names = sorted(set(v.lower() for v in hits.values()))
    placeholder_count = sum(bool(slot["placeholder"]) for slot in slots)
    return {
        "status": "PASS" if slots and not missing else "INCOMPLETE",
        "executable": exe_path.name,
        "executable_bytes": len(exe),
        "executable_sha256": hashlib.sha256(exe).hexdigest(),
        "gm_directory": gm_dir.name,
        "gm_file_count": len(known),
        "table_stride": STRIDE,
        "name_field_bytes": NAME_BYTES,
        "table_residue": residue,
        "table_start_file_offset": residue + start_slot * STRIDE,
        "matched_known_names": len(matched_names),
        "matched_name_list": matched_names,
        "slot_count_recovered": len(slots),
        "registered_gm1_file_count": len(registered),
        "placeholder_slot_count": placeholder_count,
        "unregistered_gm1_files": unregistered,
        "total_registered_pictures": total,
        "missing_non_placeholder_gm1": missing,
        "complete": not missing,
        "slots": slots,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--gm-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    report = extract_layout(args.exe, args.gm_dir)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({key: report[key] for key in (
        "status", "executable_sha256", "table_stride", "table_residue",
        "table_start_file_offset", "matched_known_names", "slot_count_recovered",
        "registered_gm1_file_count", "placeholder_slot_count", "unregistered_gm1_files",
        "total_registered_pictures", "missing_non_placeholder_gm1", "complete"
    )}, indent=2))
    return 0 if report["status"] == "PASS" else 2


if __name__ == "__main__":
    raise SystemExit(main())
