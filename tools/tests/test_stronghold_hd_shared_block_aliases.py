#!/usr/bin/env python3
"""Verify PE32 shared CFG aliases and their branch provenance against the locked executable."""

import argparse
import hashlib
import json
import struct
from pathlib import Path

import pefile

EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
EXPECTED_BYTES = 2787616
EXPECTED_VAS = (
    "0x0054841C", "0x0054841E", "0x00540B38",
    "0x0053E9BC", "0x0053E9C3", "0x0053ECFD", "0x0053E9CA", "0x0053986E", "0x0053EB00", "0x0053EB12", "0x0053EB22",
    "0x0053EB41", "0x0053EB44", "0x0053EB4E", "0x0053EB5A", "0x0053EB5D",
    "0x00534413", "0x00548EA2", "0x005485F8", "0x005485CA", "0x005427E2", "0x00542CF6",
    "0x00537BB1",
)
EXPECTED_EXTENDED_SPANS = {
    "0x00534413": {
        "size_bytes": 47,
        "instruction_count": 15,
        "bytes": "566a00ff35401a6401ff157421550085c07516e80c9300008bf0ff158020550050e8c3920000890659e888af0000c3",
    },
    "0x00548EA2": {
        "size_bytes": 16,
        "instruction_count": 4,
        "bytes": "c745fcfeffffff8b45e4e81865ffffc3",
    },
    "0x005485F8": {
        "size_bytes": 23,
        "instruction_count": 48,
        "bytes": "83fee076cd56e8c582ffff59e82e51ffffc7000c000000",
        "catalog_span_verified": True,
    },
    "0x005485CA": {
        "size_bytes": 46,
        "instruction_count": 48,
        "bytes": "85f675014656536a00ff35401a6401ff15cc2055008bf885ff75563905b81e6401743456e8d582ffff5985c0741f",
        "catalog_span_verified": True,
    },
    "0x005427E2": {
        "size_bytes": 79,
        "instruction_count": 103,
        "bytes": "837ddc0075e6c6460401830eff2b34bde0206401c1fe068bc7c1e00503f08975e4837de4ff757947e92bffffff6a406a20e85d76ffff59598945e085c074618d0cbde020640189018305c820640120",
        "catalog_span_verified": True,
    },
    "0x00542CF6": {
        "size_bytes": 13,
        "instruction_count": 4,
        "bytes": "59e83baaffff8b00e98d040000",
    },
    "0x00537BB1": {
        "size_bytes": 30,
        "instruction_count": 8,
        "bytes": "c745fcfeffffffe812000000837d08018b45e474038b45dce8fb770000c3",
        "catalog_span_verified": True,
    },
}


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
    rows = manifest.get("seeds", [])
    for va, expected_span in EXPECTED_EXTENDED_SPANS.items():
        row = next((item for item in rows if item.get("va") == va), None)
        if row is None:
            raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: missing extended span {va}")
        for key, expected_value in expected_span.items():
            if row.get(key) != expected_value:
                raise SystemExit(
                    f"SHARED_BLOCK_ALIAS_FAIL: extended span {va} {key} mismatch "
                    f"actual={row.get(key)!r} expected={expected_value!r}"
                )
    actual_vas = tuple(row.get("va") for row in rows)
    if actual_vas != EXPECTED_VAS:
        raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: unexpected alias target set: {actual_vas}")
    if any(row.get("entry_kind") != "alias" for row in rows):
        raise SystemExit("SHARED_BLOCK_ALIAS_FAIL: every manifest seed must be entry_kind=alias")

    pe = pefile.PE(str(args.exe), fast_load=True)
    catalog = json.loads(args.catalog.read_text(encoding="utf-8"))
    functions = catalog.get("functions", [])
    by_va = {int(row["address"]): row for row in functions}

    # Build a byte-exact CFG instruction map only over the pinned alias spans.
    alias_spans = [
        (int(row["va"], 16), int(row["va"], 16) + int(row["size_bytes"]))
        for row in rows
    ]
    cfg_instructions = {}
    for function in functions:
        for block in function.get("blocks", []):
            for ins in block.get("instructions", []):
                ins_va = int(ins["address"])
                if not any(start <= ins_va < end for start, end in alias_spans):
                    continue
                ins_bytes = bytes.fromhex(ins.get("bytes", ""))
                if not ins_bytes:
                    continue
                previous = cfg_instructions.get(ins_va)
                if previous is not None and previous != ins_bytes:
                    raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: conflicting CFG bytes at 0x{ins_va:08X}")
                cfg_instructions[ins_va] = ins_bytes

    for expected in rows:
        va = int(expected["va"], 16)
        size = int(expected["size_bytes"])
        catalog_row = by_va.get(va)
        allowed_catalog_kinds = {"alias"}
        # A CALL-return continuation can also be emitted as an independently
        # recovered CFG function start. Its exact return-site proof below is
        # what authorizes this one narrowly-scoped exception.
        if expected.get("call_return_evidence"):
            allowed_catalog_kinds.add("start")
        if catalog_row is None or catalog_row.get("entry_kind") not in allowed_catalog_kinds:
            actual = None if catalog_row is None else catalog_row.get("entry_kind")
            raise SystemExit(
                f"SHARED_BLOCK_ALIAS_FAIL: CFG alias row mismatch at 0x{va:08X}: "
                f"actual_entry_kind={actual!r} expected_one_of={sorted(allowed_catalog_kinds)!r}"
            )

        if expected.get("catalog_span_verified"):
            # The alias row may include predecessor/successor block context past
            # its declared entry interval. Verify every CFG instruction against
            # the PE, then prove byte-for-byte coverage of the exact entry span.
            catalog_end = catalog_row.get("end")
            if isinstance(catalog_end, str):
                catalog_end = int(catalog_end, 0)
            elif catalog_end is None:
                catalog_end = va + int(catalog_row.get("size", 0))
            catalog_span_size = int(catalog_end) - va
            span_instructions = [
                ins for block in catalog_row.get("blocks", [])
                for ins in block.get("instructions", [])
            ]
            expected_count = int(expected["instruction_count"])
            if (catalog_span_size < size or len(span_instructions) != expected_count):
                raise SystemExit(
                    "SHARED_BLOCK_ALIAS_FAIL: CFG span/count mismatch "
                    f"at 0x{va:08X} expected_entry_span={size} actual_catalog_span={catalog_span_size} "
                    f"expected_instructions={expected_count} actual_instructions={len(span_instructions)}"
                )

            span_bytes = read_va(pe, va, size)
            reconstructed = bytearray(size)
            covered = bytearray(size)
            if not any(int(ins["address"]) == va for ins in span_instructions):
                raise SystemExit(
                    f"SHARED_BLOCK_ALIAS_FAIL: CFG alias has no instruction at entry 0x{va:08X}"
                )
            for ins in span_instructions:
                ins_va = int(ins["address"])
                ins_bytes = bytes.fromhex(ins.get("bytes", ""))
                if not ins_bytes or read_va(pe, ins_va, len(ins_bytes)) != ins_bytes:
                    raise SystemExit(
                        f"SHARED_BLOCK_ALIAS_FAIL: CFG instruction bytes mismatch at 0x{ins_va:08X}"
                    )
                if va <= ins_va < va + size:
                    rel = ins_va - va
                    if ins_va + len(ins_bytes) > va + size:
                        raise SystemExit(
                            f"SHARED_BLOCK_ALIAS_FAIL: instruction crosses entry-span end at 0x{ins_va:08X}"
                        )
                    for offset, value in enumerate(ins_bytes):
                        pos = rel + offset
                        if covered[pos] and reconstructed[pos] != value:
                            raise SystemExit(
                                f"SHARED_BLOCK_ALIAS_FAIL: overlapping CFG byte conflict at 0x{ins_va:08X}"
                            )
                        reconstructed[pos] = value
                        covered[pos] = 1
            missing = next((index for index, value in enumerate(covered) if not value), None)
            if missing is not None:
                raise SystemExit(
                    f"SHARED_BLOCK_ALIAS_FAIL: CFG byte coverage gap at 0x{va + missing:08X}"
                )
            # Legacy catalog-span rows may intentionally omit a redundant
            # hex copy in the manifest (for example 0x0053E9CA). When a row
            # pins bytes, require three-way equality: manifest, CFG and PE.
            expected_hex = expected.get("bytes")
            expected_matches = (
                expected_hex is None or
                (len(expected_hex) == size * 2 and
                 bytes.fromhex(expected_hex) == span_bytes)
            )
            if bytes(reconstructed) != span_bytes or not expected_matches:
                raise SystemExit(
                    f"SHARED_BLOCK_ALIAS_FAIL: expected/CFG/PE entry-span bytes differ at 0x{va:08X}"
                )
        else:
            expected_bytes = bytes.fromhex(expected["bytes"])
            if len(expected_bytes) != size or read_va(pe, va, size) != expected_bytes:
                raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: PE bytes mismatch at 0x{va:08X}")

            cursor = va
            encoded = bytearray()
            instruction_count = 0
            while cursor < va + size:
                ins_bytes = cfg_instructions.get(cursor)
                if ins_bytes is None or cursor + len(ins_bytes) > va + size:
                    raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: CFG instruction gap at 0x{cursor:08X}")
                encoded.extend(ins_bytes)
                cursor += len(ins_bytes)
                instruction_count += 1
            if bytes(encoded) != expected_bytes or instruction_count != int(expected["instruction_count"]):
                raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: CFG byte reconstruction mismatch at 0x{va:08X}")

        fallthrough = expected.get("fallthrough_va")
        if fallthrough and va + size != int(fallthrough, 16):
            raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: fallthrough mismatch at 0x{va:08X}")

        call_target = expected.get("call_target_va")
        if call_target:
            call_bytes = read_va(pe, va, 5)
            if call_bytes[0] != 0xE8:
                raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: expected CALL at 0x{va:08X}")
            actual_target = va + 5 + struct.unpack("<i", call_bytes[1:])[0]
            if actual_target != int(call_target, 16):
                raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: CALL target mismatch at 0x{va:08X}")
            if expected.get("terminator") == "ret" and read_va(pe, va + 5, 1) != bytes([0xC3]):
                raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: missing RET at 0x{va + 5:08X}")

        for evidence in expected.get("branch_evidence", []):
            host_va = int(evidence["host_va"], 16)
            site_va = int(evidence["site_va"], 16)
            host = by_va.get(host_va)
            if host is None:
                raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: CFG evidence host missing at 0x{host_va:08X}")
            host_ins = {
                int(ins["address"]): ins
                for block in host.get("blocks", [])
                for ins in block.get("instructions", [])
            }.get(site_va)
            raw = read_va(pe, site_va, len(bytes.fromhex(evidence["bytes"])))
            if (host_ins is None or raw.hex() != evidence["bytes"] or
                    host_ins.get("bytes", "").lower() != evidence["bytes"] or
                    host_ins.get("mnemonic", "").lower() != evidence["mnemonic"].lower()):
                raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: branch provenance mismatch at 0x{site_va:08X}")
            target = evidence.get("target_va")
            if target:
                try:
                    actual_target = int(str(host_ins.get("op_str", "")).strip(), 0)
                except (TypeError, ValueError):
                    raise SystemExit(
                        f"SHARED_BLOCK_ALIAS_FAIL: non-numeric branch target operand at 0x{site_va:08X}"
                    )
                if actual_target != int(target, 16):
                    raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: branch target mismatch at 0x{site_va:08X}")
            elif host_ins.get("op_str", "").strip().lower() != evidence["op_str"].strip().lower():
                raise SystemExit(f"SHARED_BLOCK_ALIAS_FAIL: branch operand mismatch at 0x{site_va:08X}")

        for evidence in expected.get("call_return_evidence", []):
            host_va = int(evidence["host_va"], 16)
            site_va = int(evidence["site_va"], 16)
            host = by_va.get(host_va)
            host_ins = {
                int(ins["address"]): ins
                for block in (host or {}).get("blocks", [])
                for ins in block.get("instructions", [])
            }.get(site_va)
            call_bytes = read_va(pe, site_va, 5)
            expected_call = bytes.fromhex(evidence["bytes"])
            if (host is None or host_ins is None or call_bytes != expected_call or
                    call_bytes[0] != 0xE8 or
                    host_ins.get("bytes", "").lower() != evidence["bytes"] or
                    host_ins.get("mnemonic", "").lower() != "call"):
                raise SystemExit(
                    f"SHARED_BLOCK_ALIAS_FAIL: CALL-return provenance mismatch at 0x{site_va:08X}"
                )
            displacement = struct.unpack("<i", call_bytes[1:])[0]
            actual_target = site_va + 5 + displacement
            expected_target = int(evidence["call_target_va"], 16)
            return_va = site_va + 5
            try:
                catalog_target = int(str(host_ins.get("op_str", "")).strip(), 0)
            except (TypeError, ValueError):
                raise SystemExit(
                    f"SHARED_BLOCK_ALIAS_FAIL: non-numeric CALL target operand at 0x{site_va:08X}"
                )
            if (actual_target != expected_target or return_va != va or
                    return_va != int(evidence["return_va"], 16) or
                    catalog_target != expected_target):
                raise SystemExit(
                    f"SHARED_BLOCK_ALIAS_FAIL: CALL-return address/target mismatch at 0x{site_va:08X}"
                )

    print(f"SHARED_BLOCK_ALIAS_PASS={len(rows)}")
    print("SHARED_BLOCK_ALIAS_TARGETS=" + ",".join(EXPECTED_VAS))
    print(f"PE_SHA256={digest}")


if __name__ == "__main__":
    main()
