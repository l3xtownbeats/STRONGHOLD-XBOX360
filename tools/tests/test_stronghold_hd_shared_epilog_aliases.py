#!/usr/bin/env python3
"""Validate verified interior aliases for PE32 CRT and memmove epilogs."""

# CI also validates the closure workflow schema through actionlint in the host gate.
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "tools/recon/stronghold_hd_shared_epilog_aliases.json"
EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
EXPECTED_SIZE = 2_787_616
EXPECTED = {
    "0x00542891": ("PE32_CRT_SEH_EPILOG_ALIAS", "0x00542706", 6, 2, "e833cbffffc3", None),
    "0x00544DA1": ("PE32_CRT_SEH_EPILOG_ALIAS", "0x00544CEC", 16, 4, "c745fcfeffffff8b45e0e819a6ffffc3", None),
    "0x00536B14": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 7, 5, "8b45085e5fc9c3", "0x00536B04"),
    "0x00536B1C": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 11, 7, "8a0688078b45085e5fc9c3", "0x00536B04"),
    "0x00536B28": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 17, 9, "8a0688078a46018847018b45085e5fc9c3", "0x00536B04"),
    "0x00536B3C": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 23, 11, "8a0688078a46018847018a46028847028b45085e5fc9c3", "0x00536B04"),
    "0x00536CB0": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 7, 5, "8b45085e5fc9c3", "0x00536CA0"),
    "0x00536CB8": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 13, 7, "8a46038847038b45085e5fc9c3", "0x00536CA0"),
    "0x00536CC8": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 19, 9, "8a46038847038a46028847028b45085e5fc9c3", "0x00536CA0"),
    "0x00536CDC": ("PE32_MEMMOVE_EPILOG_ALIAS", "0x00536990", 25, 11, "8a46038847038a46028847028a46018847018b45085e5fc9c3", "0x00536CA0"),
}


def main() -> None:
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

    policy = data.get("policy", "")
    assert "0x00536990" in policy
    assert "forward and backward indirect jump tables" in policy
    print("SHARED_EPILOG_ALIAS_MANIFEST_PASS crt_aliases=2 memmove_aliases=8 total=10")


if __name__ == "__main__":
    main()
