#!/usr/bin/env python3
"""Validate verified interior aliases for PE32 CRT and memmove epilogs."""

# CI also validates the closure workflow schema through actionlint in the host gate.
from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "tools/recon/stronghold_hd_shared_epilog_aliases.json"
EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
EXPECTED_SIZE = 2_787_616
EXPECTED = {
    "0x00542891": ("PE32_CRT_SEH_EPILOG_ALIAS", "0x00542706", 6, 2, "e833cbffffc3", None),
    "0x00544DA1": ("PE32_CRT_SEH_EPILOG_ALIAS", "0x00544CEC", 16, 4, "c745fcfeffffff8b45e0e819a6ffffc3", None),
    "0x0054841C": ("PE32_ALLOCATOR_SHARED_EPILOG_ALIAS", "0x00548306", 8, 3, "8bc3e8a66fffffc3", None),
    "0x00536B14": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 7, 5, "8b45085e5fc9c3", "0x00536B04"),
    "0x00536B1C": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 11, 7, "8a0688078b45085e5fc9c3", "0x00536B04"),
    "0x00536B28": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 17, 9, "8a0688078a46018847018b45085e5fc9c3", "0x00536B04"),
    "0x00536B3C": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 23, 11, "8a0688078a46018847018a46028847028b45085e5fc9c3", "0x00536B04"),
    "0x00536CB0": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 7, 5, "8b45085e5fc9c3", "0x00536CA0"),
    "0x00536CB8": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 13, 7, "8a46038847038b45085e5fc9c3", "0x00536CA0"),
    "0x00536CC8": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 19, 9, "8a46038847038a46028847028b45085e5fc9c3", "0x00536CA0"),
    "0x00536CDC": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 25, 11, "8a46038847038a46028847028a46018847018b45085e5fc9c3", "0x00536CA0"),
}


def read_pe_va(data: bytes, va: int, size: int) -> bytes:
    """Read raw-backed bytes at a VA from a pinned 32-bit PE image."""
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise SystemExit("MEMMOVE_JUMP_TABLE_FAIL: invalid DOS header")
    nt = struct.unpack_from("<I", data, 0x3C)[0]
    if nt + 24 > len(data) or data[nt:nt + 4] != b"PE\0\0":
        raise SystemExit("MEMMOVE_JUMP_TABLE_FAIL: invalid PE signature")
    coff = nt + 4
    machine, section_count = struct.unpack_from("<HH", data, coff)
    optional_size = struct.unpack_from("<H", data, coff + 16)[0]
    optional = coff + 20
    if (machine != 0x14C or optional + optional_size > len(data) or
            optional_size < 32 or struct.unpack_from("<H", data, optional)[0] != 0x10B):
        raise SystemExit("MEMMOVE_JUMP_TABLE_FAIL: expected PE32/i386 image")
    image_base = struct.unpack_from("<I", data, optional + 28)[0]
    if image_base != 0x00400000:
        raise SystemExit("MEMMOVE_JUMP_TABLE_FAIL: unexpected image base")
    rva = va - image_base
    if rva < 0:
        raise SystemExit("MEMMOVE_JUMP_TABLE_FAIL: VA below image base")
    sections = optional + optional_size
    if sections + section_count * 40 > len(data):
        raise SystemExit("MEMMOVE_JUMP_TABLE_FAIL: truncated section table")
    for index in range(section_count):
        off = sections + index * 40
        virtual_address, raw_size, raw_offset = struct.unpack_from("<III", data, off + 12)
        delta = rva - virtual_address
        if 0 <= delta and delta + size <= raw_size:
            start = raw_offset + delta
            end = start + size
            if end <= len(data):
                return data[start:end]
    raise SystemExit("MEMMOVE_JUMP_TABLE_FAIL: requested VA is not raw-backed")


def validate_forward_memmove_jump_table(exe: Path) -> None:
    raw = exe.read_bytes()
    if len(raw) != EXPECTED_SIZE:
        raise SystemExit("MEMMOVE_JUMP_TABLE_FAIL: PE size mismatch")
    digest = hashlib.sha256(raw).hexdigest()
    if digest != EXPECTED_SHA256:
        raise SystemExit("MEMMOVE_JUMP_TABLE_FAIL: PE SHA-256 mismatch " + digest)
    table_va = 0x00536B04
    actual = tuple(
        int.from_bytes(read_pe_va(raw, table_va + index * 4, 4), "little")
        for index in range(4)
    )
    expected = (0x00536B14, 0x00536B1C, 0x00536B28, 0x00536B3C)
    if actual != expected:
        rendered = ", ".join("0x%08X" % value for value in actual)
        raise SystemExit("MEMMOVE_JUMP_TABLE_FAIL: unexpected table targets " + rendered)
    # 0x00536B39 is the three-byte alignment NOP immediately before the final
    # tail block. The table points to the actual block at 0x00536B3C.
    if read_pe_va(raw, 0x00536B39, 3) != bytes.fromhex("8d4900"):
        raise SystemExit("MEMMOVE_JUMP_TABLE_FAIL: expected alignment NOP at 0x00536B39")
    if 0x00536B39 in actual:
        raise SystemExit("MEMMOVE_JUMP_TABLE_FAIL: alignment NOP is not a jump-table target")
    print(
        "MEMMOVE_FORWARD_JUMP_TABLE_PASS table=0x00536B04 "
        "targets=0x00536B14,0x00536B1C,0x00536B28,0x00536B3C "
        "excluded_alignment_nop=0x00536B39"
    )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, help="exact pinned Stronghold HD 1.11 PE32")
    args = parser.parse_args()
    data = json.loads(MANIFEST.read_text(encoding="utf-8"))
    assert data.get("schema") == 1
    assert data.get("input", {}).get("executable_sha256") == EXPECTED_SHA256
    assert data.get("input", {}).get("executable_bytes") == EXPECTED_SIZE
    seeds = data.get("seeds", [])
    assert [row.get("va") for row in seeds] == list(EXPECTED), "alias order/address mismatch"
    assert len({row.get("va") for row in seeds}) == len(seeds), "duplicate alias VA"

    for row in seeds:
        va = row["va"]
        kind, host, size, count, blob, table = EXPECTED[va]
        assert row.get("kind") == kind
        assert row.get("entry_kind") == "alias"
        assert row.get("host_va") == host
        assert row.get("size_bytes") == size
        assert row.get("instruction_count") == count
        assert row.get("bytes") == blob
        assert len(bytes.fromhex(blob)) == size
        assert blob.endswith("c3"), f"{va}: epilog does not end in RET"
        assert row.get("dispatch_table_va") == table
        assert row.get("evidence"), f"{va}: missing evidence"

    # Keep the closure builder's hard-coded gate list synchronized with this
    # PE-hash-bound manifest. A stale list silently rejects newly verified aliases.
    lift_script = (ROOT / "tools/recon/lift_direct_call_closure.sh").read_text(encoding="utf-8")
    marker = "expected_shared_epilog_vas = ("
    assert marker in lift_script, "closure builder alias gate is missing"
    tuple_start = lift_script.index(marker) + len(marker)
    tuple_end = lift_script.index(")", tuple_start)
    script_vas = tuple(int(value, 16) for value in re.findall(r"0x[0-9A-Fa-f]+", lift_script[tuple_start:tuple_end]))
    manifest_vas = tuple(int(row["va"], 16) for row in seeds)
    assert script_vas == manifest_vas, (
        f"closure alias gate differs from manifest: script={script_vas!r} manifest={manifest_vas!r}"
    )

    # The final closure gate must include the same PE-hash-bound aliases as
    # the manifest and the lift script; otherwise the extra allocator epilog
    # is lifted correctly but rejected at the final acceptance gate.
    closure_workflow = (ROOT / ".github/workflows/pcrecomp-startup-closure-lift.yml").read_text(encoding="utf-8")
    workflow_marker = "expected_shared_vas = ["
    assert workflow_marker in closure_workflow, "final shared-epilog closure gate is missing"
    workflow_start = closure_workflow.index(workflow_marker) + len(workflow_marker)
    workflow_end = closure_workflow.index("]", workflow_start)
    workflow_vas = tuple(int(value, 16) for value in re.findall(r'"(0x[0-9A-Fa-f]+)"', closure_workflow[workflow_start:workflow_end]))
    assert workflow_vas == manifest_vas, (
        f"final closure gate differs from manifest: workflow={workflow_vas!r} manifest={manifest_vas!r}"
    )
    assert f"all eleven aliases must be zero-TODO lifted" in closure_workflow

    policy = data.get("policy", "")
    assert "0x00536990" in policy
    assert "forward and backward indirect jump tables" in policy
    assert "0x0054841C" in policy
    assert "four conditional branches" in policy
    print("SHARED_EPILOG_ALIAS_MANIFEST_PASS crt_aliases=2 allocator_aliases=1 memmove_aliases=8 total=11")
    if args.exe is not None:
        raw = args.exe.read_bytes()
        if len(raw) != EXPECTED_SIZE or hashlib.sha256(raw).hexdigest() != EXPECTED_SHA256:
            raise SystemExit("SHARED_EPILOG_ALIAS_FAIL: pinned PE32 identity mismatch")
        for row in seeds:
            actual = read_pe_va(raw, int(row["va"], 16), row["size_bytes"])
            expected = bytes.fromhex(row["bytes"])
            if actual != expected:
                raise SystemExit(
                    f"SHARED_EPILOG_ALIAS_FAIL: byte mismatch at {row['va']}: "
                    f"expected={expected.hex()} actual={actual.hex()}"
                )
        print(f"SHARED_EPILOG_ALIAS_BYTES_PASS aliases={len(seeds)}")
        validate_forward_memmove_jump_table(args.exe)


if __name__ == "__main__":
    main()
