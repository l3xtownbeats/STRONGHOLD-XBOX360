#!/usr/bin/env python3
"""Verify PE32 split CFG branch/continuation aliases against the locked executable."""

import argparse
import hashlib
import json
import struct
from pathlib import Path

import pefile

EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
EXPECTED_BYTES = 2787616
EXPECTED_ROWS = [
    {
        "va": "0x0054841C",
        "kind": "PE32_CRT_SEH_BRANCH_BLOCK_ALIAS",
        "host_va": "0x00548306",
        "size_bytes": 2,
        "instruction_count": 1,
        "bytes": "8bc3",
        "branch_sites": ["0x0054840D", "0x00548414"],
        "fallthrough_va": "0x0054841E",
        "evidence": "Direct conditional branches at 0x0054840D (jne +0x0D) and 0x00548414 (je +0x06) both target this exact instruction boundary. The block contains mov eax, ebx and falls through to 0x0054841E.",
    },
    {
        "va": "0x0054841E",
        "kind": "PE32_CRT_SEH_EPILOG_CONTINUATION_ALIAS",
        "host_va": "0x00548306",
        "size_bytes": 6,
        "instruction_count": 2,
        "bytes": "e8a66fffffc3",
        "call_target_va": "0x0053F3C9",
        "terminator": "ret",
        "evidence": "The fallthrough continuation from 0x0054841C calls the verified CRT cleanup helper at 0x0053F3C9 and returns.",
    },
    {
        "va": "0x00540B38",
        "kind": "PE32_CRT_SEH_RETURN_CONTINUATION_ALIAS",
        "host_va": "0x005408EA",
        "size_bytes": 6,
        "instruction_count": 2,
        "bytes": "e88ce8ffffc3",
        "call_target_va": "0x0053F3C9",
        "terminator": "ret",
        "evidence": "The pinned PE32 CFG catalog recovers 0x00540B38 as an alias instruction boundary with a six-byte cleanup continuation: CALL 0x0053F3C9 followed by RET. Xenia's exact unresolved-dispatch trace lands at this VA after the CRT startup path.",
    },
]


def read_va(pe, va, size):
    image_base = int(pe.OPTIONAL_HEADER.ImageBase)
    data = pe.get_data(va - image_base, size)
    if len(data) != size:
        raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: truncated PE data at 0x{va:08X}")
    return data


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--catalog", required=True, type=Path)
    args = parser.parse_args()

    manifest_path = Path("tools/recon/stronghold_hd_shared_block_aliases.json")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    digest = hashlib.sha256(args.exe.read_bytes()).hexdigest()
    if digest != EXPECTED_SHA256 or args.exe.stat().st_size != EXPECTED_BYTES:
        raise SystemExit("SHARED_BLOCK_ALIAS_FAIL: source PE identity mismatch")
    if manifest.get("input", {}).get("executable_sha256") != EXPECTED_SHA256:
        raise SystemExit("SHARED_BLOCK_ALIAS_FAIL: manifest PE hash mismatch")
    if manifest.get("input", {}).get("executable_bytes") != EXPECTED_BYTES:
        raise SystemExit("SHARED_BLOCK_ALIAS_FAIL: manifest PE size mismatch")
    if manifest.get("seeds") != EXPECTED_ROWS:
        raise SystemExit("SHARED_BLOCK_ALIAS_FAIL: unexpected block alias manifest rows")

    pe = pefile.PE(str(args.exe), fast_load=True)
    for row in EXPECTED_ROWS:
        va = int(row["va"], 16)
        raw = read_va(pe, va, row["size_bytes"])
        if raw.hex() != row["bytes"]:
            raise SystemExit(
                f"SHARED_BLOCK_ALIAS_FAIL: PE bytes mismatch at 0x{va:08X}: {raw.hex()}"
            )

    branch_targets = {
        0x0054840D: (bytes.fromhex("750d"), 0x0054841C),
        0x00548414: (bytes.fromhex("7406"), 0x0054841C),
    }
    for site, (expected_bytes, expected_target) in branch_targets.items():
        raw = read_va(pe, site, 2)
        if raw != expected_bytes:
            raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: branch bytes mismatch at 0x{site:08X}")
        actual_target = site + 2 + struct.unpack("<b", raw[1:2])[0]
        if actual_target != expected_target:
            raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: branch target mismatch at 0x{site:08X}")

    if 0x0054841C + 2 != 0x0054841E:
        raise SystemExit("SHARED_BLOCK_ALIAS_FAIL: branch-block fallthrough mismatch")
    for expected in EXPECTED_ROWS:
        if "call_target_va" not in expected:
            continue
        va = int(expected["va"], 16)
        call_bytes = read_va(pe, va, 5)
        if call_bytes[0] != 0xE8:
            raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: expected relative CALL at 0x{va:08X}")
        call_target = va + 5 + struct.unpack("<i", call_bytes[1:])[0]
        if call_target != int(expected["call_target_va"], 16):
            raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: cleanup call target mismatch at 0x{va:08X}")
        if expected.get("terminator") == "ret" and read_va(pe, va + 5, 1) != bytes([0xC3]):
            raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: continuation does not end in RET at 0x{va:08X}")

    catalog = json.loads(args.catalog.read_text(encoding="utf-8"))
    by_va = {int(row["address"]): row for row in catalog.get("functions", [])}
    for expected in EXPECTED_ROWS:
        va = int(expected["va"], 16)
        row = by_va.get(va)
        if row is None or row.get("entry_kind") != "alias":
            raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: catalog alias missing at 0x{va:08X}")
        # A dispatch alias can own a larger basic block than the PE instruction
        # span that justified registering this entry point. Validate the seeded
        # instruction range, not the catalog row's full block extent.
        blocks = [
            block for block in row.get("blocks", [])
            if int(block.get("start", -1)) == va
        ]
        if len(blocks) != 1:
            raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: CFG block missing at 0x{va:08X}")
        instructions = sorted(
            (
                ins for ins in blocks[0].get("instructions", [])
                if va <= int(ins.get("address", -1)) < va + expected["size_bytes"]
            ),
            key=lambda ins: int(ins["address"]),
        )
        cursor = va
        encoded = bytearray()
        for ins in instructions:
            ins_va = int(ins["address"])
            ins_bytes = bytes.fromhex(ins.get("bytes", ""))
            if ins_va != cursor or not ins_bytes:
                raise SystemExit(
                    f"SHARED_BLOCK_ALIAS_FAIL: instruction gap at 0x{va:08X}"
                )
            encoded.extend(ins_bytes)
            cursor += len(ins_bytes)
        if (
            len(instructions) != expected["instruction_count"]
            or cursor != va + expected["size_bytes"]
            or bytes(encoded) != bytes.fromhex(expected["bytes"])
        ):
            raise SystemExit(
                f"SHARED_BLOCK_ALIAS_FAIL: seeded instruction span mismatch at 0x{va:08X}"
            )

    host = by_va.get(0x00548306)
    if host is None:
        raise SystemExit("SHARED_BLOCK_ALIAS_FAIL: containing CFG host 0x00548306 missing")
    host_instructions = {
        int(ins["address"]): ins
        for block in host.get("blocks", [])
        for ins in block.get("instructions", [])
    }
    for site, mnemonic, operand in (
        (0x0054840D, "jne", "0x54841c"),
        (0x00548414, "je", "0x54841c"),
    ):
        ins = host_instructions.get(site)
        if ins is None or ins.get("mnemonic") != mnemonic or ins.get("op_str", "").lower() != operand:
            raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: CFG branch evidence mismatch at 0x{site:08X}")

    runtime_host = by_va.get(0x005408EA)
    if runtime_host is None or runtime_host.get("entry_kind") != "start":
        raise SystemExit("SHARED_BLOCK_ALIAS_FAIL: CRT continuation host 0x005408EA missing")
    runtime_host_instructions = {
        int(ins["address"]): ins
        for block in runtime_host.get("blocks", [])
        for ins in block.get("instructions", [])
    }
    for site, mnemonic, operand in (
        (0x00540B35, "or", "eax, 0xffffffff"),
        (0x00540B38, "call", "0x53f3c9"),
        (0x00540B3D, "ret", ""),
    ):
        ins = runtime_host_instructions.get(site)
        if ins is None or ins.get("mnemonic") != mnemonic or ins.get("op_str", "").lower() != operand:
            raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: CRT host CFG evidence mismatch at 0x{site:08X}")

    print("SHARED_BLOCK_ALIAS_PASS=2")
    print("SHARED_BLOCK_ALIAS_TARGETS=0x0054841C,0x0054841E")
    print(f"PE_SHA256={digest}")



    # Runtime follow-up: the latest Xenia trace reaches 0x00540B38 after
    # executing the CRT startup routine at 0x005408EA. Emit the exact PE bytes
    # and catalog ownership so the next alias decision is based on the pinned
    # executable rather than guessing at CALL/RET or stack semantics.
    import capstone
    runtime_fault_va = 0x00540B38
    runtime_bytes = read_va(pe, runtime_fault_va, 16)
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    decoded = [
        {
            "va": f"0x{ins.address:08X}",
            "size": ins.size,
            "bytes": ins.bytes.hex(),
            "mnemonic": ins.mnemonic,
            "op_str": ins.op_str,
        }
        for ins in decoder.disasm(runtime_bytes, runtime_fault_va)
    ]
    print("RUNTIME_FAULT_ALIAS_DIAGNOSTIC=" + json.dumps({
        "va": f"0x{runtime_fault_va:08X}",
        "bytes": runtime_bytes.hex(),
        "instructions": decoded,
    }, sort_keys=True))
    containing = [
        row for row in catalog.get("functions", [])
        if int(row.get("address", -1)) <= runtime_fault_va < int(row.get("end", -1))
    ]
    print("RUNTIME_FAULT_CATALOG_OWNERSHIP=" + json.dumps([
        {
            "address": f"0x{int(row['address']):08X}",
            "end": f"0x{int(row['end']):08X}",
            "entry_kind": row.get("entry_kind"),
            "name": row.get("name"),
        } for row in containing
    ], sort_keys=True))


if __name__ == "__main__":
    main()
